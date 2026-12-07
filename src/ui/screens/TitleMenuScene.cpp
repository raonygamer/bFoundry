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
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <span>
#include <cmath>
#include <array>
#include <ranges>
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
        // last frame; the scene lays the same out in a column, where the ruler_ line 2 has
        // its content, from the prompts' glyphs' left, the rows indented so that their labels
        // start where the prompts' do, as the movie's do.
        // A left-aligned field's text starts 4 in from its bounds: Apt's FieldInset, then the
        // 2 the game's layout keeps at either side of the bounds.
        constexpr float FieldTextLeft = FieldInset.X + 2.f;
        // The page's margins down the stage: the logo at its top, the prompts at its foot.
        constexpr float PageTop = 36.f;
        constexpr float PageBottom = 20.f;

        // g_BLACK_Logo, of the front end's shared common movie (Common.bin): one shape,
        // 256 by 32, showing its image 21, BLACK_Logo.tif, the top eighth of common's only
        // texture page, mapped whole, its mesh at half intensity; Main has it at 0.75, its
        // top left a little in from the column, at its top.
        constexpr std::string_view LogoMovie = "common";
        constexpr Point LogoSize = { 192.f, 24.f };
        constexpr Rect LogoUV = { 0.f, 0.f, 1.f, 0.125f };
        constexpr float LogoLeft = 6.3f;

        // The buttons' text fields, under the logo, 25 apart: size 15, ff6f917c, left
        // aligned, their text 4 in.
        constexpr float RowsBelowLogo = 67.f;
        constexpr float RowPitch = 25.f;
        constexpr float RowSize = 15.f;
        constexpr Colour RowTint = shaded(0xFF6F917C);

        // Control_Prompt_SELECT_Ver and Control_Prompt_CONFIRM (corexbox), 28 apart, their
        // labels, $FE_SELECT and $FE_CONFIRM, size 15, white. The device's glyphs stand as
        // the footers had them: 20 across, 4 before the label.
        constexpr float PromptPitch = 28.f;
        constexpr float PromptSize = 15.f;

        // Each button's clip (BkMenuButton's movieClip, 19 frames). Its highlight, frames 1
        // to 10, scales it up to 1.1 around its row's left middle and takes its colour to
        // white: each frame multiplies by 1 - t and adds t times 254, t from 0 to 1; frames
        // 11 to 19 play it back.
        constexpr Point HighlightPivot = { 0.f, 0.5f };
        // Its 10th frame, where it stops highlighted (HighlightFrame, (19 + 1) / 2).
        constexpr float HighlightFrame = 9.f;
        constexpr float ClipFrames = 19.f;
        constexpr float HighlightScale = 0.1f;
        constexpr float HighlightAdd = 254.f / 255.f;

        // Main's ButtonSelector, common's Button_Selector_Animation, on the focused row
        // (LockSelectorPos): its box, open, 250 by 26, its bars 2 wide, its left line from
        // the ruler_ line 2's rail's back, its right running to the screen's edge. Laid
        // out on the row, centred down it, its box reaching a little left of the row to frame
        // the label.
        constexpr Point SelectorBox = { 250.f, 26.f };
        constexpr float SelectorBarWidth = 2.f;
        constexpr float SelectorInset = 5.f;
        // Above and below a row, what the selector's box takes past it.
        constexpr float SelectorOver = (RowPitch - SelectorBox.Y) / 2.f;

        // Between the rows shown and the prompts, a row's height; the rows' view cuts them
        // there, and a little above their top, where the highlight scales the first.
        constexpr float RowsGap = RowPitch;
        constexpr float ViewAbove = 2.f;

        // TextAnim, 95 frames, plays from the page's first frame, on past Main's stop at 29.
        // Each row shows at once, the top one at frame 43 and each next 3 frames after, with
        // a flash over it (ch17, 10 frames): a white box where the selector's would be on
        // the row, flickering, then fading; it stops at its last frame, which shows nothing.
        constexpr float TextAnimFrames = 95.f;
        constexpr float RowsShownAt = 43.f;
        constexpr float RowsShownApart = 3.f;
        constexpr std::array<float, 10> StripOpacity = { 1.f, 0x4C / 255.f, 1.f, 0x4C / 255.f, 1.f, 1.f, 0xBF / 255.f, 0x7F / 255.f, 0x3F / 255.f, 0.f };

        // TextAnim's markers (d13 and d15, ch15), a white dash 10 by 2 and one 2 by 10,
        // trace the rows from frame 23 to 57: the first along their top, from the right, then
        // down their left; the second down their right, then along their bottom, from the
        // right. They flicker until 61 and are gone at 62. The movie's paths, by frame, give
        // only how far along each side a dash is: the interface places them around the
        // selector's box over the rows shown, each dash's inner edge on theirs, as
        // MenuSweepAxis does.
        constexpr Point MarkerAcross = { 10.f, 2.f };
        constexpr float MarkersFrom = 23.f;
        constexpr std::array<float, 5> MarkersFlicker = { 0x4C / 255.f, 1.f, 0x4C / 255.f, 1.f, 0.f };
        constexpr std::array<Point, 35> TopMarkerPath = { {
            { 257.f, 0.f }, { 256.45f, 0.f }, { 254.85f, 0.f }, { 252.2f, 0.f }, { 248.5f, 0.f }, { 243.75f, 0.f }, { 237.9f, 0.f }, { 231.f, 0.f }, { 223.f, 0.f }, { 214.f, 0.f }, { 203.9f, 0.f }, { 192.75f, 0.f },
            { 180.55f, 0.f }, { 167.25f, 0.f }, { 152.9f, 0.f }, { 137.5f, 0.f }, { 121.05f, 0.f }, { 103.55f, 0.f }, { 84.95f, 0.f }, { 65.3f, 0.f }, { 44.6f, 0.f }, { 22.85f, 0.f }, { 0.f, 0.f }, { 0.f, 0.0068f },
            { 0.f, 0.0263f }, { 0.f, 0.0598f }, { 0.f, 0.106f }, { 0.f, 0.1654f }, { 0.f, 0.2383f }, { 0.f, 0.3244f }, { 0.f, 0.4236f }, { 0.f, 0.536f }, { 0.f, 0.662f }, { 0.f, 0.8011f }, { 0.f, 0.9533f },
        } };
        constexpr std::array<Point, 35> RightMarkerPath = { {
            { 261.2f, 0.0467f }, { 261.2f, 0.0506f }, { 261.2f, 0.0618f }, { 261.2f, 0.0803f }, { 261.2f, 0.1065f }, { 261.2f, 0.1396f }, { 261.2f, 0.1809f }, { 261.2f, 0.2291f }, { 261.2f, 0.285f },
            { 261.2f, 0.3482f }, { 261.2f, 0.4193f }, { 261.2f, 0.4971f }, { 261.2f, 0.5832f }, { 261.2f, 0.6761f }, { 261.2f, 0.7768f }, { 261.2f, 0.8847f }, { 261.2f, 1.f }, { 260.4f, 1.f },
            { 258.05f, 1.f }, { 254.1f, 1.f }, { 248.55f, 1.f }, { 241.45f, 1.f }, { 232.75f, 1.f }, { 222.5f, 1.f }, { 210.65f, 1.f }, { 197.2f, 1.f }, { 182.2f, 1.f }, { 165.6f, 1.f }, { 147.4f, 1.f },
            { 127.65f, 1.f }, { 106.35f, 1.f }, { 83.4f, 1.f }, { 58.95f, 1.f }, { 32.85f, 1.f }, { 5.2f, 1.f },
        } };

        constexpr std::array<std::span<const Point>, 2> MarkerPaths = { TopMarkerPath, RightMarkerPath };

        // A held key's value at frame: its own, until the next.
        template <std::size_t Extent>
        float heldAt(const std::array<float, Extent>& keys, float frame) noexcept
        {
            return keys[std::min(static_cast<std::size_t>(std::max(frame, 0.f)), Extent - 1)];
        }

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
        // From the bottom, as Main has them: the rulers, on the stage, and the page.
        const NodeID rulersStage = box(tree, scaled, "rulers-stage", Stage);
        tree.editLayout(rulersStage).Align = { 0.5f, 0.5f };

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
        // From the ruler_ line 2's rail's back, as it carries it in and out, to the screen's
        // right edge, as high as the stage: the page, its column where the ruler has its
        // content (RulerBlueprint::ContentInset). In it,
        // the menu, the logo with the rows under it, from the top, growing down, and the
        // prompts, from the bottom, growing up. The rows show as many as fit above the
        // prompts, scrolling to the focus.
        const float pageEdge = Rest.Line.X + lineRuler.railBack();
        const NodeID right = tree.create(scaled, "right-of-centre");
        Layout& rightLayout = tree.editLayout(right);
        rightLayout.Width = Length::fraction(0.5f);
        rightLayout.Height = Length::fixed(Stage.Y);
        rightLayout.Align = { 1.f, 0.5f };
        m_Page = tree.create(right, "page");
        Layout& pageLayout = tree.editLayout(m_Page);
        pageLayout.Margin.Left = pageEdge - Stage.X / 2.f;
        pageLayout.Padding = { lineRuler.ContentInset, PageTop, 0.f, PageBottom };
        tree.add<Stack>(m_Page, Stack{});

        const NodeID menu = tree.create(m_Page, "menu");
        tree.add<Stack>(menu, Stack{});
        const NodeID logoNode = box(tree, menu, "logo", LogoSize);
        tree.editLayout(logoNode).Margin.Left = LogoLeft;
        if (logo != 0)
        {
            tree.add<Image>(logoNode, Image{ .ID = logo, .UV = LogoUV, .Tint = Shaded });
        }

        // The rows' labels start where the prompts' do.
        const ButtonPromptBlueprint select = ButtonPromptBlueprint::select({});
        m_RowsView = tree.create(menu, "rows-view");
        Layout& viewLayout = tree.editLayout(m_RowsView);
        const float rowsIndent = select.Slot + select.Gap - FieldTextLeft;
        viewLayout.Margin = { rowsIndent, RowsBelowLogo, 0.f, RowsGap };
        m_RowsNode = tree.create(m_RowsView, "rows");
        tree.add<Stack>(m_RowsNode, Stack{});
        // Under the rows, on the focused one, the selector: from the page's edge, the
        // ruler's rail's back, where its left line starts, to the screen's edge.
        m_Selector = tree.create(m_RowsNode, "selector");
        Layout& selectorLayout = tree.editLayout(m_Selector);
        selectorLayout.Absolute = true;
        selectorLayout.Height = Length::fixed(SelectorBox.Y);
        const float rowsLeft = lineRuler.ContentInset + rowsIndent;
        selectorLayout.Margin = { -rowsLeft, SelectorOver, 0.f, 0.f };
        tree.add<ButtonSelector>(m_Selector, ButtonSelector{ .Movie = ButtonSelector::Clip::Menu, .Frame = 0.f, .Lines = Shaded, .BoxWidth = SelectorBox.X, .BoxLeft = rowsLeft - SelectorInset, .BarWidth = SelectorBarWidth });
        // Each row across the rows: its clip, the label, which its highlight scales, and over
        // it, unscaled, its flash, where the selector's box would be on it.
        for (const MenuButton& button : m_Buttons)
        {
            const NodeID row = tree.create(m_RowsNode, button.ID);
            tree.editLayout(row).Height = Length::fixed(RowPitch);
            const NodeID clip = tree.create(row, "clip");
            tree.editLayout(clip).Width = Length::fit();
            tree.editTransform(clip).Pivot = HighlightPivot;
            const NodeID text = tree.create(clip, "label");
            Layout& textLayout = tree.editLayout(text);
            textLayout.Width = Length::fit();
            textLayout.Height = Length::fit();
            textLayout.Margin.Left = FieldTextLeft;
            textLayout.Align.Y = 0.5f;
            // By its capitals, centred down the row, as the selector and flash are.
            tree.add<Text>(text, Text{ .Size = RowSize, .Tint = RowTint, .Capitals = true });
            addLabel(text, button.Label);
            const NodeID strip = tree.create(row, "flash");
            Layout& stripLayout = tree.editLayout(strip);
            stripLayout.Width = Length::fixed(SelectorBox.X);
            stripLayout.Margin = { -SelectorInset, SelectorOver, 0.f, SelectorOver };
            tree.add<Fill>(strip, Fill{ .Tint = Shaded });
            tree.editTransform(strip).Opacity = 0.f;
            m_Rows.push_back({ .Node = row, .Clip = clip, .Strip = strip });
        }
        // The movie's PagePrepare focuses its first (SetFocusButton): highlighted, the
        // selector on it.
        if (!m_Rows.empty())
        {
            highlight(m_Rows[m_Focus]);
        }

        // The markers that trace the rows as they come in, over the menu.
        m_Markers = tree.create(menu, "markers");
        Layout& markersLayout = tree.editLayout(m_Markers);
        markersLayout.Absolute = true;
        markersLayout.Width = Length::fixed(0.f);
        markersLayout.Height = Length::fixed(0.f);
        for (std::size_t index = 0; index < m_MarkerNodes.size(); index++)
        {
            const Point size = index == 0 ? MarkerAcross : Point{ MarkerAcross.Y, MarkerAcross.X };
            m_MarkerNodes[index] = box(tree, m_Markers, "marker", size);
            tree.add<Fill>(m_MarkerNodes[index], Fill{ .Tint = Shaded });
            tree.editTransform(m_MarkerNodes[index]).Visible = false;
            const std::span<const Point> path = MarkerPaths[index];
            const auto [left, right] = std::ranges::minmax(path | std::views::transform(&Point::X));
            const auto [top, bottom] = std::ranges::minmax(path | std::views::transform(&Point::Y));
            m_Sweeps[index][0].measure(path, &Point::X, left, right);
            m_Sweeps[index][1].measure(path, &Point::Y, top, bottom);
        }

        const NodeID prompts = tree.create(m_Page, "prompts");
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
        showMarkers();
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
        if (tree.transform(m_Page).Translation != carried)
        {
            tree.editTransform(m_Page).Translation = carried;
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

    std::size_t TitleMenuScene::rowsShown() const
    {
        const float height = nodes().slot(m_RowsView).Height;
        return std::min(m_Rows.size(), std::max<std::size_t>(static_cast<std::size_t>(std::floor(height / RowPitch)), 1));
    }

    void TitleMenuScene::showRows()
    {
        NodeTree& tree = nodes();
        // Scrolled so that the focus shows, a row at a time, once laid out.
        if (!m_Rows.empty() && tree.slot(m_RowsView).Height > 0.f)
        {
            const std::size_t shown = rowsShown();
            if (m_Focus < m_FirstRow)
            {
                m_FirstRow = m_Focus;
            }
            else if (m_Focus >= m_FirstRow + shown)
            {
                m_FirstRow = m_Focus + 1 - shown;
            }
            m_FirstRow = std::min(m_FirstRow, m_Rows.size() - shown);
            // Across, all the page has and the selector's left line past it; down, the rows
            // that show whole, the highlight's growth and the selector's box over them.
            const Rect& view = tree.slot(m_RowsView);
            const std::optional<Rect> clip = Rect{ -Stage.X, -ViewAbove, view.Width + 2.f * Stage.X, static_cast<float>(shown) * RowPitch + 2.f * ViewAbove };
            if (tree.transform(m_RowsView).Clip != clip)
            {
                tree.editTransform(m_RowsView).Clip = clip;
            }
            // Gliding to it with the selector, as the focused row highlights.
            const float target = -static_cast<float>(m_FirstRow) * RowPitch;
            const float progress = glide();
            if (!m_ScrollFrom || progress >= 1.f)
            {
                m_ScrollFrom = target;
            }
            m_Scroll = *m_ScrollFrom + (target - *m_ScrollFrom) * progress;
            const Point scrolled = { 0.f, m_Scroll };
            if (tree.transform(m_RowsNode).Translation != scrolled)
            {
                tree.editTransform(m_RowsNode).Translation = scrolled;
            }
        }

        for (std::size_t index = 0; index < m_Rows.size(); index++)
        {
            const Row& row = m_Rows[index];
            // TextAnim shows it at once, at its frame, its flash over it.
            const float since = m_TextFrame - (RowsShownAt + RowsShownApart * static_cast<float>(index));
            const float highlighted = highlightOf(row.Frame);
            Transform transform = tree.transform(row.Clip);
            transform.Opacity = since >= 0.f ? 1.f : 0.f;
            transform.Scale = { 1.f + HighlightScale * highlighted, 1.f + HighlightScale * highlighted };
            // Apt adds to the colours it draws at half intensity.
            const float add = HighlightAdd * highlighted * Shaded[0];
            transform.Colour = { .Multiply = { 1.f - highlighted, 1.f - highlighted, 1.f - highlighted }, .Add = { add, add, add } };
            if (tree.transform(row.Clip) != transform)
            {
                tree.editTransform(row.Clip) = transform;
            }
            const float flash = since >= 0.f ? heldAt(StripOpacity, since) : 0.f;
            if (tree.transform(row.Strip).Opacity != flash)
            {
                tree.editTransform(row.Strip).Opacity = flash;
            }
        }
    }

    void TitleMenuScene::showMarkers()
    {
        NodeTree& tree = nodes();
        const float frame = m_TextFrame - MarkersFrom;
        const auto keys = static_cast<float>(TopMarkerPath.size());
        const bool shown = frame >= 0.f && frame < keys + static_cast<float>(MarkersFlicker.size()) - 1.f && !m_Rows.empty() && tree.slot(m_RowsView).Height > 0.f;
        for (const NodeID marker : m_MarkerNodes)
        {
            if (tree.transform(marker).Visible != shown)
            {
                tree.editTransform(marker).Visible = shown;
            }
        }
        if (!shown)
        {
            return;
        }
        // Around the flashes of the rows that show, as the view has them, in the menu's
        // units, which the markers' node starts at.
        const Point rows = tree.slot(m_RowsView).origin() + tree.slot(m_RowsNode).origin() + tree.transform(m_RowsNode).Translation;
        const std::size_t last = m_FirstRow + rowsShown() - 1;
        const Rect first = tree.slot(m_Rows[m_FirstRow].Strip);
        const Rect end = tree.slot(m_Rows[last].Strip);
        const Point top = rows + tree.slot(m_Rows[m_FirstRow].Node).origin() + first.origin();
        const Point bottom = rows + tree.slot(m_Rows[last].Node).origin() + end.origin() + end.size();
        const float opacity = frame < keys ? 1.f : heldAt(MarkersFlicker, frame - keys);
        const float whole = std::min(std::floor(frame), keys - 1.f);
        const float u = std::min(frame - whole, 1.f);
        const auto index = static_cast<std::size_t>(whole);
        const std::size_t next = std::min(index + 1, TopMarkerPath.size() - 1);
        for (std::size_t marker = 0; marker < m_MarkerNodes.size(); marker++)
        {
            const std::span<const Point> path = MarkerPaths[marker];
            const auto& [across, down] = m_Sweeps[marker];
            const Point size = tree.slot(m_MarkerNodes[marker]).size();
            const auto place = [&](std::size_t at)
            {
                return Point{ across.place(at, path[at].X, top.X, bottom.X, 0.f, size.X), down.place(at, path[at].Y, top.Y, bottom.Y, 0.f, size.Y) };
            };
            const Point from = place(index);
            Transform transform = tree.transform(m_MarkerNodes[marker]);
            transform.Translation = from + (place(next) - from) * u;
            transform.Opacity = opacity;
            if (tree.transform(m_MarkerNodes[marker]) != transform)
            {
                tree.editTransform(m_MarkerNodes[marker]) = transform;
            }
        }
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
        if (m_Rows.empty() || nodes().slot(m_RowsView).Height <= 0.f)
        {
            return;
        }

        // Down the rows, gliding to the focused one as its clip highlights, by its frame over
        // its 10th (InterpSelector), and on it once it is (LockSelectorPos).
        const float target = tree.slot(m_Rows[m_Focus].Node).Y;
        const float progress = glide();
        if (!m_SelectorFrom || progress >= 1.f)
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

    float TitleMenuScene::glide() const noexcept
    {
        const Row& focused = m_Rows[m_Focus];
        return focused.Playing && focused.Frame < HighlightFrame ? std::min((focused.Frame + 1.f) / (HighlightFrame + 1.f), 1.f) : 1.f;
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
        m_TextFrame = 0.f;
        if (!interface::MenuTiming::animations())
        {
            // Run through at once, its sounds with it.
            m_Played = OpenedAt;
            m_TextFrame = TextAnimFrames;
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
        showMarkers();
        showSelector();
        const float played = interface::MenuTiming::animations() ? movieMilliseconds(time.Delta) : ClosedAt;
        if (m_Released)
        {
            m_Played += played;
            m_TextFrame = std::min(m_TextFrame + played / FrameMilliseconds, TextAnimFrames);
            return;
        }
        const FrontEnd* const frontEnd = FrontEnd::current();
        if (!frontEnd || frontEnd->PageState != FrontEnd::RunningPage)
        {
            return;
        }
        m_Played += movieMilliseconds(time.Delta);
        m_TextFrame = interface::MenuTiming::animations() ? std::min(m_TextFrame + movieMilliseconds(time.Delta) / FrameMilliseconds, TextAnimFrames) : TextAnimFrames;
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
        // Let go before it opened, it is gone at once, as the front end has it.
        if (!playsOut(std::min(m_Played, OpenedAt) / FrameMilliseconds, LastFrame + 1u))
        {
            return false;
        }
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
        if (m_ScrollFrom)
        {
            m_ScrollFrom = m_Scroll;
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
