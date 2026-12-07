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
#include <span>
#include <cmath>
#include <array>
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

        // Main's rulers, its Rolling number& bar (d1) and its ruler_ line 2 (d5), where its
        // frames put them, each key held until the next: in from the right over frames 0 to
        // 11, held until 20, parted to the left by 29, where they rest open; let go, back
        // off to the right by 39. At rest, each stands on its own side of the window between
        // their rails, through which the film shows as it is; their curtains hang out to
        // either side, under the rest. The window runs between the rails' edges that face
        // it, the rulers at its sides, their points as far down as Main has them; they move
        // from there.
        struct RulerKey
        {
            std::uint16_t Frame;
            Point RollingBar, Line;
        };

        constexpr std::array<RulerKey, 31> RulerKeys = { {
            { 0, { 784.2f, 245.35f }, { 726.35f, 229.45f } },
            { 1, { 677.7f, 245.35f }, { 627.6f, 229.2f } },
            { 2, { 581.35f, 245.35f }, { 538.25f, 228.95f } },
            { 3, { 495.15f, 245.4f }, { 458.3f, 228.75f } },
            { 4, { 419.1f, 245.35f }, { 387.8f, 228.55f } },
            { 5, { 353.15f, 245.35f }, { 326.65f, 228.4f } },
            { 6, { 297.35f, 245.35f }, { 274.9f, 228.25f } },
            { 7, { 251.75f, 245.35f }, { 232.6f, 228.15f } },
            { 8, { 216.25f, 245.35f }, { 199.65f, 228.05f } },
            { 9, { 190.9f, 245.35f }, { 176.15f, 228.f } },
            { 10, { 175.65f, 245.35f }, { 162.05f, 227.95f } },
            { 11, { 170.6f, 245.3f }, { 157.3f, 227.95f } },
            { 21, { 160.1f, 245.3f }, { 169.9f, 227.95f } },
            { 22, { 150.85f, 245.3f }, { 181.f, 227.95f } },
            { 23, { 142.8f, 245.3f }, { 190.65f, 227.95f } },
            { 24, { 136.05f, 245.3f }, { 198.8f, 227.95f } },
            { 25, { 130.5f, 245.3f }, { 205.45f, 227.95f } },
            { 26, { 126.15f, 245.3f }, { 210.65f, 227.95f } },
            { 27, { 123.05f, 245.3f }, { 214.35f, 227.95f } },
            { 28, { 121.2f, 245.3f }, { 216.55f, 227.95f } },
            { 29, { 120.6f, 245.3f }, { 217.3f, 227.95f } },
            { 30, { 246.7f, 245.5f }, { 314.3f, 227.95f } },
            { 31, { 359.5f, 245.65f }, { 401.1f, 227.95f } },
            { 32, { 459.05f, 245.8f }, { 477.7f, 228.f } },
            { 33, { 545.3f, 245.9f }, { 544.1f, 228.f } },
            { 34, { 618.3f, 246.f }, { 600.25f, 228.f } },
            { 35, { 678.1f, 246.1f }, { 646.2f, 228.f } },
            { 36, { 724.55f, 246.15f }, { 681.95f, 228.f } },
            { 37, { 757.7f, 246.2f }, { 707.5f, 228.f } },
            { 38, { 777.6f, 246.25f }, { 722.8f, 228.f } },
            { 39, { 784.2f, 246.25f }, { 727.9f, 228.f } },
        } };
        constexpr RulerKey Rest = RulerKeys[20];
        static_assert(Rest.Frame == 29);

        // The movie's frame.
        constexpr float FrameMilliseconds = 33.f;
        // SNDOpen plays its sound 9 frames after PagePrepare starts it (gotoAndPlay(2), the
        // sound on frame 10).
        constexpr float OpenSoundAt = 9.f * FrameMilliseconds;
        // Main stops open at its frame 29; let go, it plays on to its last, 39, where Update
        // says it has gone (FERelease 1).
        constexpr std::uint16_t OpenFrame = 29;
        constexpr std::uint16_t LastFrame = 39;
        constexpr float OpenedAt = OpenFrame * FrameMilliseconds;
        constexpr float ClosedAt = (LastFrame - OpenFrame) * FrameMilliseconds;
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
        const float windowLeft = Rest.RollingBar.X + left.railEdge();
        const NodeID window = tree.create(stage, "rulers");
        Layout& windowLayout = tree.editLayout(window);
        windowLayout.Width = Length::fixed(Rest.Line.X + right.railEdge() - windowLeft);
        windowLayout.Margin.Left = windowLeft;
        for (const auto& [blueprint, at, side] : { std::tuple{ left, Rest.RollingBar, 0.f }, std::tuple{ right, Rest.Line, 1.f } })
        {
            const NodeID holder = tree.create(window, "ruler");
            Layout& holderLayout = tree.editLayout(holder);
            holderLayout.Width = Length::fixed(0.f);
            holderLayout.Height = Length::fixed(0.f);
            holderLayout.Align = { side, 0.f };
            holderLayout.Margin.Top = at.Y;
            blueprint.construct(tree, holder);
            m_Rulers[static_cast<std::size_t>(side)] = { holder, -blueprint.railEdge() };
        }
        showRulers();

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

    void TitleMenuScene::showRulers()
    {
        // Main's frame on the movie's clock, drawn between frames: before the page runs, its
        // first; open, its frame 29; let go, its closing's.
        const float played = std::max(m_Played, 0.f) / FrameMilliseconds;
        const float frame = m_Released ? std::min(OpenFrame + played, static_cast<float>(LastFrame)) : std::min(played, static_cast<float>(OpenFrame));
        const float whole = std::floor(frame);
        const RulerKey& from = heldKey(std::span(RulerKeys), static_cast<std::uint32_t>(whole));
        const RulerKey& to = heldKey(std::span(RulerKeys), static_cast<std::uint32_t>(whole) + 1);
        const float u = frame - whole;
        const std::array<Point, 2> moved = { from.RollingBar + (to.RollingBar - from.RollingBar) * u - Rest.RollingBar, from.Line + (to.Line - from.Line) * u - Rest.Line };
        NodeTree& tree = nodes();
        for (std::size_t index = 0; index < m_Rulers.size(); index++)
        {
            const Point translation = { m_Rulers[index].Across + moved[index].X, moved[index].Y };
            if (tree.transform(m_Rulers[index].Holder).Translation != translation)
            {
                tree.editTransform(m_Rulers[index].Holder).Translation = translation;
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
            // Run through at once, its sounds with it.
            m_Played = OpenedAt;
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
        showRulers();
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
