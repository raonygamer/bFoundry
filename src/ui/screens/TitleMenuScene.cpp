#include "TitleMenuScene.hpp"

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/blueprints/ButtonPromptBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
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

        // Each button's clip (BkMenuButton's movieClip, 19 frames) stands at its origin, 0.1
        // across and 11 down from its field's bounds. Its highlight, frames 1 to 10, scales
        // it around its origin up to 1.1 and takes its colour to white: each frame multiplies
        // by 1 - t and adds t times 254, t from 0 to 1; frames 11 to 19 play it back.
        constexpr Point ClipOrigin = { 0.1f, 11.f };
        // Its 10th frame, where it stops highlighted (HighlightFrame, (19 + 1) / 2).
        constexpr float HighlightFrame = 9.f;
        constexpr float ClipFrames = 19.f;
        constexpr float HighlightScale = 0.1f;
        constexpr float HighlightAdd = 254.f / 255.f;

        // Main's ButtonSelector, common's Button_Selector_Animation, which the movie's script
        // stands at the focused clip's origin (LockSelectorPos): 0.3 left of it and 0.4 down,
        // as Main and TextAnim are placed. Its box, open, from (-5, -13) in it, 250 by 26, its
        // bars 2 wide; its left line 45 long, onto the ruler_ line 2's rail, its right 400,
        // which the scene runs to the screen's edge. Its node starts where the left line ends.
        constexpr Point SelectorBox = { 250.f, 26.f };
        constexpr float SelectorLeftLine = 45.f;
        constexpr float SelectorBarWidth = 2.f;
        constexpr Point SelectorAt = { ClipOrigin.X - 0.3f - 5.f - SelectorLeftLine, ClipOrigin.Y + 0.4f - 13.f };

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

        // How far a clip's frame has it highlighted, from 0 to 1.
        float highlightOf(float frame) noexcept
        {
            return frame <= HighlightFrame ? frame / HighlightFrame : std::max((ClipFrames - 1.f - frame) / HighlightFrame, 0.f);
        }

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
        // From the bottom, as Main has them: the rulers, the selector, and the logo, the rows
        // and the prompts. The rulers and the rest are each on the stage; the selector is on
        // a band as high, across the screen, its right line running to the screen's edge.
        const NodeID rulersStage = box(tree, scaled, "rulers-stage", Stage);
        tree.editLayout(rulersStage).Align = { 0.5f, 0.5f };
        const NodeID band = tree.create(scaled, "selector-band");
        Layout& bandLayout = tree.editLayout(band);
        bandLayout.Height = Length::fixed(Stage.Y);
        bandLayout.Align = { 0.f, 0.5f };
        // From the stage's centre to the screen's right edge, the selector's node starting
        // where its margin, which follows the rows, puts it from there.
        const NodeID right = tree.create(band, "right");
        Layout& rightLayout = tree.editLayout(right);
        rightLayout.Width = Length::fraction(0.5f);
        rightLayout.Align = { 1.f, 0.f };
        m_Selector = tree.create(right, "selector");
        tree.editLayout(m_Selector).Height = Length::fixed(SelectorBox.Y);
        tree.add<ButtonSelector>(m_Selector, ButtonSelector{ .Movie = ButtonSelector::Clip::Menu, .Frame = 0.f, .Lines = Shaded, .BoxWidth = SelectorBox.X, .BoxLeft = SelectorLeftLine, .BarWidth = SelectorBarWidth });
        const NodeID stage = box(tree, scaled, "stage", Stage);
        tree.editLayout(stage).Align = { 0.5f, 0.5f };

        // Under the rest, their curtains with them.
        const RulerBlueprint left = ruler(RulerType::RollingBar);
        const RulerBlueprint lineRuler = ruler(RulerType::Line);
        const float windowLeft = Rest.RollingBar.X + left.railEdge();
        const NodeID window = tree.create(rulersStage, "rulers");
        Layout& windowLayout = tree.editLayout(window);
        windowLayout.Width = Length::fixed(Rest.Line.X + lineRuler.railEdge() - windowLeft);
        windowLayout.Margin.Left = windowLeft;
        for (const auto& [blueprint, at, side] : { std::tuple{ left, Rest.RollingBar, 0.f }, std::tuple{ lineRuler, Rest.Line, 1.f } })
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
        // The logo, the rows under it, and the prompts at the foot, which the ruler_ line 2
        // carries in and out.
        const NodeID column = tree.create(stage, "column");
        m_Column = column;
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
        m_RowsNode = rows;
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
            m_Rows.push_back({ .Node = row });
        }
        // The movie's PagePrepare focuses its first (SetFocusButton): highlighted, the
        // selector on it.
        if (!m_Rows.empty())
        {
            highlight(m_Rows[m_Focus]);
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
        showRulers();
        showRows();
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
        // Main moves the logo, TextAnim and the prompts across with the ruler_ line 2, each
        // within a few units of it.
        const Point carried = { moved[1].X, 0.f };
        if (tree.transform(m_Column).Translation != carried)
        {
            tree.editTransform(m_Column).Translation = carried;
        }
    }

    void TitleMenuScene::advance(float frames)
    {
        for (Row& row : m_Rows)
        {
            if (!row.Playing)
            {
                continue;
            }
            const float was = row.Frame;
            row.Frame += frames;
            // Its 10th frame stops it; past its last, it is back on its first, which stops it.
            if (was < HighlightFrame && row.Frame >= HighlightFrame)
            {
                row.Frame = HighlightFrame;
                row.Playing = false;
            }
            else if (row.Frame >= ClipFrames)
            {
                row.Frame = 0.f;
                row.Playing = false;
            }
        }
        if (m_Scanning)
        {
            // Past its last frame, it is back on its first, which stops it.
            m_Scan += frames;
            if (m_Scan >= ButtonSelector::ScanFrames + 1.f)
            {
                m_Scan = 0.f;
                m_Scanning = false;
            }
        }
    }

    void TitleMenuScene::showRows()
    {
        NodeTree& tree = nodes();
        for (const Row& row : m_Rows)
        {
            const float shown = highlightOf(row.Frame);
            const Rect& slot = tree.slot(row.Node);
            Transform transform = tree.transform(row.Node);
            transform.Scale = { 1.f + HighlightScale * shown, 1.f + HighlightScale * shown };
            if (slot.Width > 0.f && slot.Height > 0.f)
            {
                transform.Pivot = { ClipOrigin.X / slot.Width, ClipOrigin.Y / slot.Height };
            }
            // Apt adds to the colours it draws at half intensity.
            const float add = HighlightAdd * shown * Shaded[0];
            transform.Colour = { .Multiply = { 1.f - shown, 1.f - shown, 1.f - shown }, .Add = { add, add, add } };
            if (tree.transform(row.Node) != transform)
            {
                tree.editTransform(row.Node) = transform;
            }
        }
    }

    float TitleMenuScene::selectorTop() const
    {
        const NodeTree& tree = nodes();
        return tree.slot(m_Column).Y + tree.slot(m_RowsNode).Y + tree.slot(m_Rows[m_Focus].Node).Y + SelectorAt.Y;
    }

    void TitleMenuScene::showSelector()
    {
        NodeTree& tree = nodes();
        // Main's frame 29 plays it, from its next frame, until it stops open; Main's frame 30,
        // as the page is let go, sends it to its 11th, which shows nothing.
        float frame = 0.f;
        if (!m_Released && !m_Rows.empty())
        {
            frame = std::clamp((m_Played - OpenedAt) / FrameMilliseconds, 0.f, ButtonSelector::OpenFrame);
        }
        if (const ButtonSelector* const selector = std::as_const(tree).get<ButtonSelector>(m_Selector); selector && (selector->Frame != frame || selector->Scan != m_Scan))
        {
            ButtonSelector* const edited = tree.edit<ButtonSelector>(m_Selector);
            edited->Frame = frame;
            edited->Scan = m_Scan;
        }
        // Not until the rows are laid out.
        if (m_Rows.empty() || tree.slot(m_RowsNode).Height <= 0.f)
        {
            return;
        }

        // Across, from the stage's centre, where its node starts.
        const float left = tree.slot(m_Column).X + tree.slot(m_RowsNode).X + SelectorAt.X - Stage.X / 2.f;
        if (tree.layout(m_Selector).Margin.Left != left)
        {
            tree.editLayout(m_Selector).Margin.Left = left;
        }

        // Down, gliding to the focused row as its clip highlights, by its frame over its
        // 10th (InterpSelector), and on it once it is (LockSelectorPos).
        const float target = selectorTop();
        const Row& focused = m_Rows[m_Focus];
        float progress = 1.f;
        if (m_SelectorFrom && focused.Playing && focused.Frame < HighlightFrame)
        {
            progress = std::min((focused.Frame + 1.f) / (HighlightFrame + 1.f), 1.f);
        }
        else
        {
            m_SelectorFrom = target;
        }
        m_SelectorTop = *m_SelectorFrom + (target - *m_SelectorFrom) * progress;
        const Point translation = { 0.f, m_SelectorTop };
        if (tree.transform(m_Selector).Translation != translation)
        {
            tree.editTransform(m_Selector).Translation = translation;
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
        // The clips play on the movie's clock; with animations off, they are where they stop.
        advance(interface::MenuTiming::animations() ? movieMilliseconds(time.Delta) / FrameMilliseconds : ClipFrames + ButtonSelector::ScanFrames);
        showRulers();
        showRows();
        showSelector();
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
        // ChangeFocusButton: the old button let go, the selector's Scan played, the selector
        // gliding from where it stands, the new button highlighted.
        play(black::FrontEnd::Sound::Scroll);
        unhighlight(m_Rows[m_Focus]);
        m_Scanning = true;
        if (m_SelectorFrom)
        {
            m_SelectorFrom = m_SelectorTop;
        }
        m_Focus = static_cast<std::size_t>((static_cast<std::ptrdiff_t>(m_Focus) + step + count) % count);
        highlight(m_Rows[m_Focus]);
    }

    void TitleMenuScene::highlight(Row& row) noexcept
    {
        // Past its 10th, it goes to the frame across from it there and plays.
        const float frame = std::floor(row.Frame) + 1.f;
        if (frame > HighlightFrame + 1.f)
        {
            row.Frame = 2.f * (HighlightFrame + 1.f) - frame;
            if (row.Frame >= HighlightFrame)
            {
                row.Frame = HighlightFrame;
                row.Playing = false;
                return;
            }
        }
        row.Playing = true;
    }

    void TitleMenuScene::unhighlight(Row& row) noexcept
    {
        // Before its 10th, it goes to the frame across from it there and plays.
        const float frame = std::floor(row.Frame) + 1.f;
        if (frame < HighlightFrame + 1.f)
        {
            row.Frame = 2.f * HighlightFrame + 1.f - frame;
        }
        row.Playing = true;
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
