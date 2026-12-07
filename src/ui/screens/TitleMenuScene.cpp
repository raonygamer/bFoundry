#include "TitleMenuScene.hpp"

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <tuple>
#include <utility>
#include <variant>

namespace foundry::ui::screens
{
    namespace
    {
        using fixes::layout::FrontEnd;
        using fixes::layout::MenuInput;
        using namespace scene;

        // The movie lays Main out by hand, at frame 29, once open, and its TextAnim at its
        // last frame; the scene lays the same out in a column, from the prompts' glyphs'
        // left, the rows indented so that their labels start where the prompts' do, at
        // 285.5, as the movie's do.
        constexpr float ColumnLeft = 261.5f;
        // A left-aligned field's text starts 4 in from its bounds: Apt's FieldInset, then the
        // 2 the game's layout keeps at either side of the bounds.
        constexpr float FieldTextLeft = FieldInset.X + 2.f;
        constexpr float ColumnTop = 53.9f;

        // g_BLACK_Logo, of the front end's shared common movie (Common.bin): one shape,
        // 256 by 32, showing its image 21, BLACK_Logo.tif, the top eighth of common's only
        // texture page, mapped whole, its mesh at half intensity; Main has it at 0.75, its
        // top left at (267.8, 53.9).
        constexpr std::string_view LogoMovie = "common";
        constexpr Point LogoSize = { 192.f, 24.f };
        constexpr Rect LogoUV = { 0.f, 0.f, 1.f, 0.125f };
        constexpr float LogoLeft = 267.8f - ColumnLeft;

        // The buttons' text fields, their bounds' tops at 144.9, 169.8 and 194.9, 25 apart,
        // their left at 281.5: size 15, ff6f917c, left aligned, their text 4 in, at 285.5.
        constexpr float RowsTop = 144.9f;
        constexpr float RowPitch = 25.f;
        constexpr float RowSize = 15.f;
        constexpr Colour RowTint = shaded(0xFF6F917C);

        // Control_Prompt_SELECT_Ver and Control_Prompt_CONFIRM (corexbox), their glyphs
        // centred down at 404 and 431.9, their labels, $FE_SELECT and $FE_CONFIRM, size 15,
        // white, from 285.5. The device's glyphs stand as the footers had them: 20 across,
        // 4 before the label.
        constexpr float PromptsBottom = 441.9f;
        constexpr float PromptPitch = 28.f;
        constexpr float PromptSize = 15.f;

        // Main's rulers, open, at its frame 29: its Rolling number& bar (d1) at (120.6, 245.3)
        // and its ruler_ line 2 (d5) at (217.3, 227.95), each standing on its own side of
        // the window between their rails, through which the film shows as it is; their
        // curtains hang out to either side, under the rest. The window runs between the
        // rails' edges that face it, the rulers at its sides, their points as far down as
        // Main has them.
        constexpr Point RollingBarAt = { 120.6f, 245.3f };
        constexpr Point LineAt = { 217.3f, 227.95f };

        // The movie's frame.
        constexpr float FrameMilliseconds = 33.f;
        // SNDOpen plays its sound 9 frames after PagePrepare starts it (gotoAndPlay(2), the
        // sound on frame 10).
        constexpr float OpenSoundAt = 9.f * FrameMilliseconds;
        // Its closing: let go, Main plays from frame 29, where it stopped open, to its last,
        // 40, where Update says it has gone (FERelease 1).
        constexpr float ClosedAt = 11.f * FrameMilliseconds;
        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode once left idle.
        constexpr std::uint32_t Film = 2;
        // Both movies' OPTIONS opens the Xbox's options page.
        constexpr std::string_view OptionsPage = "OptionsMenuXbox";

        MenuButton pageButton(std::string id, std::string label, std::string page)
        {
            return { .ID = std::move(id), .Label = MenuLabel::gameString(std::move(label)), .Action = OpenPage{ std::move(page) } };
        }

        // The buttons each movie's PagePrepare makes, top to bottom, and where they open.
        std::vector<MenuButton> baseButtons(TitleMenuSet set)
        {
            std::vector<MenuButton> buttons;
            if (set == TitleMenuSet::Continue)
            {
                buttons.push_back(pageButton("continue-mission", "$FE_CONTINUEMISSION", "MissionModeSelect"));
                buttons.push_back(pageButton("options", "$FE_OPTIONS", std::string(OptionsPage)));
                buttons.push_back(pageButton("operator-profile", "$FE_OPERATORPROFILE", "OperatorProfile"));
            }
            else
            {
                buttons.push_back(pageButton("start-mission", "$FE_STARTMISSION", "Difficulty"));
                buttons.push_back(pageButton("options", "$FE_OPTIONS", std::string(OptionsPage)));
            }
            return buttons;
        }
    }

    std::unique_ptr<PageScene> TitleMenuScene::make(events::EventBus& events, TitleMenuSet set)
    {
        std::vector<MenuButton> buttons = baseButtons(set);
        TitleMenuBuilding building(set, buttons);
        events.publish(building);
        const bjit::Address logo = texturePage(LogoMovie, 0);
        if (logo == 0)
        {
            Logger::warn("ui: title menu: {} texture not loaded", LogoMovie);
        }
        Logger::info("ui: title menu: {} buttons", buttons.size());
        return std::make_unique<TitleMenuScene>(std::move(buttons), building.Focus, logo);
    }

    TitleMenuScene::TitleMenuScene(std::vector<MenuButton> buttons, std::size_t focus, bjit::Address logo) :
        m_Buttons(std::move(buttons)),
        m_Focus(m_Buttons.empty() ? 0 : std::min(focus, m_Buttons.size() - 1))
    {
        NodeTree& tree = nodes();
        const NodeID scaled = tree.create(tree.root(), "interface");
        tree.add<CanvasScaler>(scaled, CanvasScaler{ .Reference = Stage });
        const NodeID stage = box(tree, scaled, "stage", Stage);
        tree.editLayout(stage).Align = { 0.5f, 0.5f };

        // Under the rest, their curtains with them.
        const RulerBlueprint left = ruler(RulerType::RollingBar);
        const RulerBlueprint right = ruler(RulerType::Line);
        const float windowLeft = RollingBarAt.X + left.railEdge();
        const NodeID window = tree.create(stage, "rulers");
        Layout& windowLayout = tree.editLayout(window);
        windowLayout.Width = Length::fixed(LineAt.X + right.railEdge() - windowLeft);
        windowLayout.Margin.Left = windowLeft;
        for (const auto& [blueprint, at, side] : { std::tuple{ left, RollingBarAt, 0.f }, std::tuple{ right, LineAt, 1.f } })
        {
            const NodeID holder = tree.create(window, "ruler");
            Layout& holderLayout = tree.editLayout(holder);
            holderLayout.Width = Length::fixed(0.f);
            holderLayout.Height = Length::fixed(0.f);
            holderLayout.Align = { side, 0.f };
            holderLayout.Margin.Top = at.Y;
            tree.editTransform(holder).Translation = { -blueprint.railEdge(), 0.f };
            blueprint.construct(tree, holder);
        }

        // The logo, the rows under it, and the prompts at the foot.
        const NodeID column = tree.create(stage, "column");
        Layout& columnLayout = tree.editLayout(column);
        columnLayout.Width = Length::fit();
        columnLayout.Margin.Left = ColumnLeft;
        columnLayout.Padding.Top = ColumnTop;
        columnLayout.Padding.Bottom = Stage.Y - PromptsBottom;
        tree.add<Stack>(column, Stack{});

        const NodeID logoNode = box(tree, column, "logo", LogoSize);
        tree.editLayout(logoNode).Margin.Left = LogoLeft;
        if (logo != 0)
        {
            tree.add<Image>(logoNode, Image{ .ID = logo, .UV = LogoUV, .Tint = Shaded });
        }

        const ButtonPromptBlueprint select = ButtonPromptBlueprint::select({});
        const NodeID rows = tree.create(column, "rows");
        Layout& rowsLayout = tree.editLayout(rows);
        rowsLayout.Width = Length::fit();
        rowsLayout.Height = Length::fit();
        rowsLayout.Margin.Left = select.Slot + select.Gap - FieldTextLeft;
        rowsLayout.Margin.Top = RowsTop - ColumnTop - LogoSize.Y;
        tree.add<Stack>(rows, Stack{});
        for (const MenuButton& button : m_Buttons)
        {
            const NodeID row = tree.create(rows, button.ID);
            Layout& rowLayout = tree.editLayout(row);
            rowLayout.Width = Length::fit();
            rowLayout.Height = Length::fixed(RowPitch);
            const NodeID text = tree.create(row, "label");
            Layout& textLayout = tree.editLayout(text);
            textLayout.Width = Length::fit();
            textLayout.Height = Length::fit();
            textLayout.Margin.Left = FieldTextLeft;
            textLayout.Margin.Top = FieldInset.Y;
            tree.add<Text>(text, Text{ .Size = RowSize, .Tint = RowTint });
            addLabel(text, button.Label);
        }

        // What is left between the rows and the prompts.
        tree.editLayout(tree.create(column, "space")).Height = Length::fill();

        const NodeID prompts = tree.create(column, "prompts");
        Layout& promptsLayout = tree.editLayout(prompts);
        promptsLayout.Width = Length::fit();
        promptsLayout.Height = Length::fit();
        tree.add<Stack>(prompts, Stack{ .Spacing = PromptPitch - select.Glyph.Y });
        for (ButtonPromptBlueprint prompt : { ButtonPromptBlueprint::select({}), ButtonPromptBlueprint::confirm({}) })
        {
            prompt.Size = PromptSize;
            prompt.Tint = Shaded;
            const NodeID made = prompt.construct(tree, prompts);
            const bool selects = prompt.Button == select.Button;
            addLabel(tree.find(made, "label"), MenuLabel::gameString(selects ? "$FE_SELECT" : "$FE_CONFIRM"));
        }
        setFont();
    }

    void TitleMenuScene::addLabel(NodeID node, const MenuLabel& label)
    {
        Label added = { .Node = node, .From = label.From };
        if (label.From == MenuLabel::Source::GameString)
        {
            // Without its "$".
            const std::string_view name = std::string_view(label.Value).substr(label.Value.starts_with('$') ? 1 : 0);
            added.Game = GameStringText(node, name);
        }
        else if (label.From == MenuLabel::Source::Text)
        {
            added.Key = label.Value;
        }
        else if (Text* const text = nodes().edit<Text>(node))
        {
            text->Value = label.Value;
        }
        m_Labels.push_back(std::move(added));
        refreshLabels();
    }

    void TitleMenuScene::refreshLabels()
    {
        const I18n& texts = runtime().texts();
        for (Label& label : m_Labels)
        {
            if (label.From == MenuLabel::Source::GameString)
            {
                label.Game.refresh(nodes());
            }
            else if (label.From == MenuLabel::Source::Text && label.Revision != texts.revision())
            {
                label.Revision = texts.revision();
                if (Text* const text = nodes().edit<Text>(label.Node))
                {
                    text->Value = texts.text({}, label.Key);
                }
            }
        }
    }

    bool TitleMenuScene::setFont()
    {
        const GPointer<const Font> font = menuFont();
        if (!font)
        {
            return false;
        }
        for (const Label& label : m_Labels)
        {
            if (Text* const text = nodes().edit<Text>(label.Node))
            {
                text->Font = font.address();
            }
        }
        m_HasFont = true;
        return true;
    }

    void TitleMenuScene::prepare(FrontEnd& frontEnd)
    {
        if (fixes::layout::FrontEndState* const state = fixes::layout::FrontEndState::current())
        {
            state->Film = Film;
            state->LoopFilm = 1;
        }
        frontEnd.AllowAttractMode = 1;
        m_Played = 0.f;
        if (!interface::MenuTiming::animations())
        {
            m_OpenSounded = true;
            play(black::FrontEnd::Sound::Expand);
        }
    }

    void TitleMenuScene::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        if (!m_HasFont)
        {
            setFont();
        }
        refreshLabels();
        if (m_Released)
        {
            m_Played += interface::MenuTiming::animations() ? movieMilliseconds(time.Delta) : ClosedAt;
            return;
        }
        const FrontEnd* const frontEnd = FrontEnd::current();
        if (!frontEnd || frontEnd->PageState != FrontEnd::RunningPage)
        {
            return;
        }
        m_Played += movieMilliseconds(time.Delta);
        if (!m_OpenSounded && m_Played >= OpenSoundAt)
        {
            m_OpenSounded = true;
            play(black::FrontEnd::Sound::Expand);
        }
    }

    void TitleMenuScene::frontEndUpdate(FrontEnd& frontEnd)
    {
        // The movie's Update takes input from its first frame until it is let go; once a
        // page is asked for, the front end moves on.
        if (m_Released || !frontEnd.requested().empty())
        {
            return;
        }
        switch (frontEnd.Input)
        {
        case MenuInput::Up:
            move(-1);
            break;
        case MenuInput::Down:
            move(1);
            break;
        case MenuInput::Confirm:
            play(confirm(frontEnd) ? black::FrontEnd::Sound::Proceed : black::FrontEnd::Sound::Cancel);
            break;
        case MenuInput::Back:
            // The title menu has nowhere to go back to.
            play(black::FrontEnd::Sound::Cancel);
            break;
        default:
            break;
        }
    }

    bool TitleMenuScene::release()
    {
        m_Released = true;
        m_Played = interface::MenuTiming::animations() ? 0.f : ClosedAt;
        play(black::FrontEnd::Sound::Collapse);
        return true;
    }

    bool TitleMenuScene::playedOut() const
    {
        return m_Released && m_Played >= ClosedAt;
    }

    void TitleMenuScene::move(std::ptrdiff_t step)
    {
        // A button with no neighbour does nothing (ChangeFocusButton).
        if (m_Buttons.size() < 2)
        {
            return;
        }
        const auto count = static_cast<std::ptrdiff_t>(m_Buttons.size());
        m_Focus = static_cast<std::size_t>((static_cast<std::ptrdiff_t>(m_Focus) + step + count) % count);
        play(black::FrontEnd::Sound::Scroll);
    }

    bool TitleMenuScene::confirm(FrontEnd& frontEnd)
    {
        if (m_Buttons.empty())
        {
            return false;
        }
        const MenuButton& button = m_Buttons[m_Focus];
        if (const OpenPage* const page = std::get_if<OpenPage>(&button.Action))
        {
            Logger::info("ui: title menu: {} -> {}", button.ID, page->Page);
            return frontEnd.open(page->Page);
        }
        if (const MenuCallback* const callback = std::get_if<MenuCallback>(&button.Action))
        {
            Logger::info("ui: title menu: {}", button.ID);
            return *callback && (*callback)(frontEnd);
        }
        return false;
    }
}
