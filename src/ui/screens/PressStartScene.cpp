#include <foundry/ui/screens/PressStartScene.hpp>

#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MenuEvents.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <string>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using namespace scene;

        /// Size of either half of the centred logo.
        ///
        /// The scene centres the elements horizontally and retains their movie heights. The movie's
        /// hand-placed pieces sit a few units off centre.
        ///
        /// @note PressStart's first texture page stores the left half below the right.
        constexpr Point LogoHalf = { 256.f, 128.f };
        constexpr float LogoTop = 71.7f; ///< Height of the logo's top edge below the stage origin.
        /// Lower half of the texture, placed on the left.
        constexpr Rect LogoLeftUV = { 0.f, 0.5f, 1.f, 0.5f };
        /// Upper half of the texture, placed on the right.
        constexpr Rect LogoRightUV = { 0.f, 0.f, 1.f, 0.5f };

        /// A text field of the movie's, its bounds centred, their top where the stage has it, 2 above its origin:
        /// its text set FieldInset in, laid out across the bounds less the inset at either side.
        struct Field
        {
            std::string_view Name; ///< String table key and local name for the field.
            float Top;             ///< Upper edge measured down from the stage origin.
            Point Bounds;          ///< Outer width and height before the text inset.
            float Size;            ///< Font size in stage units.
            Colour Tint;           ///< Pre-ramp text colour.
            bool Wraps;            ///< Whether to wrap lines within the remaining height.
        };

        /// Single-line title prompt.
        ///
        /// @note Main places its clips at (-1, 110) then (1, -12) with the field at (-187, 2) and a width of 379.
        constexpr Field PressStart = { "FE_PRESSSTARTTOBEGIN", 338.7f, { 379.f, 31.35f }, 15.f, ShadedFromARGB(0xFF6F917C), false };
        /// Length of the looping PRESS START pulse.
        ///
        /// @note The movie's 30-frame sprite keys all RGB channels together toward white and back, holding the
        ///       final frames. Apt halves additive intensity.
        constexpr std::size_t PulseFrames = 30;

        /// Shared RGB adjustment for a frame of the prompt's pulse.
        struct PulseKey
        {
            std::uint8_t Multiply, ///< RGB gain in units of 1/255.
                Add;               ///< RGB offset before half-intensity shading.
        };

        /// Authored keys before the hold at the end of each loop.
        constexpr std::array<PulseKey, 25> Pulse = { {
            { 0xFF, 0x00 },
            { 0xE3, 0x1B },
            { 0xC6, 0x38 },
            { 0xAA, 0x54 },
            { 0x8D, 0x70 },
            { 0x71, 0x8D },
            { 0x54, 0xA9 },
            { 0x38, 0xC5 },
            { 0x1B, 0xE2 },
            { 0x00, 0xFE },
            { 0x10, 0xED },
            { 0x21, 0xDC },
            { 0x32, 0xCB },
            { 0x43, 0xBA },
            { 0x54, 0xA9 },
            { 0x65, 0x98 },
            { 0x76, 0x87 },
            { 0x88, 0x76 },
            { 0x99, 0x65 },
            { 0xAA, 0x54 },
            { 0xBB, 0x43 },
            { 0xCC, 0x32 },
            { 0xDD, 0x21 },
            { 0xEE, 0x10 },
            { 0xFF, 0x00 },
        } };

        /// Horizontal ruler positions held until the next key.
        ///
        /// @note Main places ruler_ line 2 at depth 1 on the right and Rolling number& bar at depth 146 on the
        ///       left. Their final opening positions define the resting rails, centred within a unit, with their
        ///       middles at stage centre.
        struct RulerKey
        {
            std::uint16_t Frame; ///< First Main frame displaying this placement.
            float Right,         ///< Right ruler position in Main.
                Left;            ///< Left ruler position in Main.
        };

        /// Placement changes during the opening, hold and closing.
        constexpr std::array<RulerKey, 26> RulerKeys = { {
            { 0, 379.6f, 433.55f },
            { 1, 313.65f, 365.85f },
            { 2, 254.f, 304.6f },
            { 3, 200.6f, 249.85f },
            { 4, 153.5f, 201.5f },
            { 5, 112.65f, 159.6f },
            { 6, 78.1f, 124.15f },
            { 7, 49.85f, 95.1f },
            { 8, 27.85f, 72.55f },
            { 9, 12.15f, 56.45f },
            { 10, 2.75f, 46.8f },
            { 11, -0.4f, 43.55f },
            { 17, 56.9f, -13.75f },
            { 18, 106.55f, -63.4f },
            { 19, 148.6f, -105.45f },
            { 20, 183.f, -139.8f },
            { 21, 209.7f, -166.55f },
            { 22, 228.8f, -185.65f },
            { 23, 240.3f, -197.15f },
            { 24, 244.1f, -200.95f },
            { 126, 162.6f, -119.45f },
            { 127, 81.1f, -37.95f },
            { 128, -0.4f, 43.55f },
            { 129, 210.7f, 260.2f },
            { 130, 337.4f, 390.2f },
            { 131, 379.6f, 433.55f },
        } };
        constexpr RulerKey Rest = RulerKeys[19]; ///< End of the opening movement at frame 24.
        constexpr float RailSpan = 505.375f;     ///< Separation of the page-facing edges at rest.
        static_assert(Rest.Frame == 24);
        /// The frame the page is let go at, from which its closing plays.
        constexpr std::uint16_t ReleasedFrame = 125;
        /// Main's frames, 0 to 131.
        constexpr std::uint32_t MainFrames = 132;

        /// Samples the ruler timeline without interpolation.
        ///
        /// @param frame Zero-based Main frame.
        /// @return Last placement at or before the frame.
        RulerKey RulersAt(std::uint32_t frame) noexcept
        {
            return HeldKey(std::span(RulerKeys), frame);
        }

        /// Top edge of the centred highlight behind PRESS START.
        ///
        /// @note Main places ButtonSelector at (3.75, 110.15). Its open box begins at (-176, -13) and measures
        ///       350 by 26, with lines to the rails.
        constexpr float SelectorTop = 337.85f;
        /// Open dimensions in stage units.
        constexpr Point SelectorBox = { 350.f, 26.f };

        /// Wrapping legal field with height-limited lines.
        ///
        /// @note Main places its clip at (0, 193.55) and the field at (-255, -22) with bounds 514.95 wide.
        constexpr Field Legal = { "FE_LEGALSCREENTEXT", 410.25f, { 514.95f, 40.8f }, 14.f, Shaded, true };
        /// Under it, as many lines down as it takes, the runner's and the runtime's versions.
        constexpr float CreditSize = 11.f;
        constexpr float CreditSpacing = 2.f; ///< Vertical gap after the last line of legal text.

        /// Duration of one Main frame in milliseconds.
        constexpr float FrameMilliseconds = 33.f;
        /// End of the boosted hold in milliseconds.
        ///
        /// @note Main frame 124 listens for the player's start press.
        constexpr float OpenedAt = 124.f * FrameMilliseconds;
        /// Delay before the opening sound.
        ///
        /// @note SNDOpen starts at gotoAndPlay(2) and sounds on frame 10, nine frames after the start.
        constexpr float OpenSoundAt = 9.f * FrameMilliseconds;
        /// Duration in milliseconds of Main frames 125 through 131.
        constexpr float ClosedAt = 7.f * FrameMilliseconds;
        /// Looping second film requested by PagePrepare alongside idle attract mode.
        constexpr std::uint32_t Film = 2;

        /// Converts the prompt's colour keys into interpolated tracks.
        ///
        /// @return A shared clip holding the final pose until the loop repeats.
        std::shared_ptr<const AnimationClip> GetPulse()
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = static_cast<float>(PulseFrames) * FrameSeconds;
            AnimationTrack multiply = { .Property = AnimatedProperty::ColourMultiply };
            AnimationTrack add = { .Property = AnimatedProperty::ColourAdd };
            for (std::size_t frame = 0; frame < Pulse.size(); frame++)
            {
                const float time = static_cast<float>(frame) * FrameSeconds;
                multiply.Keys.push_back({ time, static_cast<float>(Pulse[frame].Multiply) / 255.f });
                add.Keys.push_back({ time, static_cast<float>(Pulse[frame].Add) / 255.f * Shaded[0] });
            }
            clip->Tracks.push_back(std::move(multiply));
            clip->Tracks.push_back(std::move(add));
            return clip;
        }

        /// Centres a box across a layer and preserves its vertical alignment as its size changes.
        ///
        /// @param tree Destination scene tree.
        /// @param parent Container receiving the new node.
        /// @param name Local child name.
        /// @param top Top edge at the movie's reference height.
        /// @param size Dimensions in stage units.
        /// @return New child handle.
        NodeID Centred(NodeTree& tree, NodeID parent, std::string_view name, float top, Point size)
        {
            const NodeID made = Box(tree, parent, name, size);
            tree.EditLayout(made).Align = { 0.5f, top / (Stage.Y - size.Y) };
            return made;
        }

        /// Layer order preserving the whole rulers above the revealed logo and legal text.
        ///
        /// @note Main's mask originally covers the strips. The scene keeps them intact below the selector lines,
        ///       with PRESS START above the selector and clipped to the same reveal.
        enum Stacking : std::int16_t
        {
            /// Logo and legal text cut to the space between the rails.
            Revealed,
            /// Curtains and complete ruler strips.
            Rulers,
            Prompt ///< Selector and pulsing label above the rulers, clipped like the logo.
        };

        /// Adds a full-width layer initially hidden by an empty clip.
        ///
        /// @param tree Destination scene tree.
        /// @param frame Node containing the rails.
        /// @param layer Drawing order relative to the rulers.
        /// @return New layer handle.
        NodeID AddRevealed(NodeTree& tree, NodeID frame, Stacking layer)
        {
            const NodeID made = Box(tree, frame, "revealed", { RailSpan, Stage.Y });
            Transform& transform = tree.EditTransform(made);
            transform.Clip = Rect{};
            transform.Layer = layer;
            return made;
        }

        /// Places a shaded segment of the logo beside the other half.
        ///
        /// @param tree Destination scene tree.
        /// @param logo Container spanning both halves.
        /// @param name Local child name.
        /// @param texture Borrowed movie texture address.
        /// @param align Horizontal alignment, zero left and one right.
        /// @param uv Region of the logo texture.
        void AddLogoHalf(NodeTree& tree, NodeID logo, std::string_view name, bjit::guest::Address texture, float align, const Rect& uv)
        {
            const NodeID made = Box(tree, logo, name, LogoHalf);
            tree.EditLayout(made).Align = { align, 0.f };
            tree.Add<Image>(made, Image{ .ID = texture, .UV = uv, .Tint = Shaded });
        }

        /// Insets text within the field and binds its localized string.
        ///
        /// @param tree Destination scene tree.
        /// @param parent Container receiving the new node.
        /// @param field Movie typography and wrapping constraints.
        /// @param text Output binding for later string refreshes.
        /// @return Text node fitted to the visible lines.
        NodeID FieldText(NodeTree& tree, NodeID parent, const Field& field, GameStringText& text)
        {
            const Point bounds = field.Bounds;
            const NodeID node = tree.Create(parent, "text");
            Layout& layout = tree.EditLayout(node);
            const float width = bounds.X - 2.f * FieldInset.X;
            layout.Width = Length::Fixed(width);
            layout.Height = Length::Fit();
            layout.Margin.Left = FieldInset.X;
            layout.Margin.Top = FieldInset.Y;
            Text shown = { .Size = field.Size, .Tint = field.Tint, .Align = { 0.5f, 0.f } };
            if (field.Wraps)
            {
                shown.WrapWidth = width;
                shown.MaxHeight = bounds.Y - FieldInset.Y;
            }
            tree.Add<Text>(node, std::move(shown));
            text = GameStringText(node, field.Name);
            text.Refresh(tree);
            return node;
        }

        /// Formats the version credit below the legal text.
        ///
        /// @return Runtime version preceded by the runner version when available.
        std::string GetCredit()
        {
            const std::string_view runner = foundry::GetRunner().Startup.RunnerVersion;
            return runner.empty() ? std::format("FOUNDRY {}", FOUNDRY_MOD_VERSION) : std::format("RUNNER {} / FOUNDRY {}", runner, FOUNDRY_MOD_VERSION);
        }
    }

    std::unique_ptr<PageScene> PressStartScene::Make(GPointer<const char> movie)
    {
        const bjit::guest::Address texture = TexturePage(movie, 0);
        if (texture == 0)
        {
            Logger::Warn("ui: PressStart: texture not loaded");
            return nullptr;
        }
        return std::make_unique<PressStartScene>(texture);
    }

    PressStartScene::PressStartScene(bjit::guest::Address texture)
    {
        NodeTree& tree = GetNodes();
        const NodeID root = tree.GetRoot();
        *tree.Edit<CanvasScaler>(root) = { .Reference = Stage, .FollowsUIScale = false };
        const NodeID frame = Box(tree, root, "frame", { RailSpan, Stage.Y });
        tree.EditLayout(frame).Align = { 0.5f, 0.5f };

        // The masks travel with the rails in stage units. The logo and legal text already
        // occupy the full opening at their original size, so only the prompt can grow further.
        revealed = { AddRevealed(tree, frame, Revealed), AddRevealed(tree, frame, Prompt) };
        tree.Add<CanvasScaler>(revealed[0], CanvasScaler{ .Scaling = CanvasScaler::Mode::Bounded, .Reference = { RailSpan, Stage.Y } });
        tree.Add<CanvasScaler>(revealed[1], CanvasScaler{ .Scaling = CanvasScaler::Mode::Bounded, .Reference = PressStart.Bounds });
        const NodeID logo = Centred(tree, revealed[0], "logo", LogoTop, { 2.f * LogoHalf.X, LogoHalf.Y });
        AddLogoHalf(tree, logo, "logo left", texture, 0.f, LogoLeftUV);
        AddLogoHalf(tree, logo, "logo right", texture, 1.f, LogoRightUV);
        // The legal text, then the credit under its lines, centred as its bounds.
        const NodeID legalStack = Centred(tree, revealed[0], Legal.Name, Legal.Top, Legal.Bounds);
        tree.Add<Stack>(legalStack, Stack{ .Spacing = CreditSpacing });
        const NodeID legal = FieldText(tree, legalStack, Legal, strings[1]);
        const NodeID credits = tree.Create(legalStack, "credit");
        Layout& creditLayout = tree.EditLayout(credits);
        creditLayout.Width = Length::Fixed(Legal.Bounds.X - 2.f * FieldInset.X);
        creditLayout.Height = Length::Fit();
        creditLayout.Margin.Left = FieldInset.X;
        tree.Add<Text>(credits, Text{ .Value = GetCredit(), .Size = CreditSize, .Tint = Shaded, .Align = { 0.5f, 0.f } });

        // Each ruler's point stands at the frame's edge on its side, its rail's edge on it,
        // its rail's middle at the frame's.
        constexpr std::array<RulerType, 2> Types = { RulerType::Line, RulerType::RollingBar };
        for (std::size_t index = 0; index < Types.size(); index++)
        {
            const RulerBlueprint blueprint = Ruler(Types[index]);
            const NodeID holder = tree.Create(frame, "rulers");
            Layout& layout = tree.EditLayout(holder);
            layout.Width = Length::Fixed(0.f);
            layout.Height = Length::Fixed(0.f);
            layout.Align = { index == 0 ? 1.f : 0.f, 0.5f };
            const Rect rail = blueprint.GetRail();
            railEdges[index] = blueprint.GetRailEdge();
            Transform& transform = tree.EditTransform(holder);
            transform.Translation = { -railEdges[index], -(rail.Y + rail.Height / 2.f) };
            transform.Layer = Rulers;
            blueprint.Construct(tree, holder);
            rulers[index] = holder;
        }
        // The selector spans its layer. Its box and prompt share one scale and centre.
        selector = tree.Create(revealed[1], "selector");
        Layout& selectorLayout = tree.EditLayout(selector);
        selectorLayout.Height = Length::Fixed(SelectorBox.Y);
        selectorLayout.Align.Y = SelectorTop / (Stage.Y - SelectorBox.Y);
        tree.Add<ButtonSelector>(selector, ButtonSelector{ .Frame = 0.f, .Lines = Shaded, .BoxWidth = SelectorBox.X, .BoxLeft = {} });
        pressStart = Box(tree, selector, PressStart.Name, PressStart.Bounds);
        Layout& promptLayout = tree.EditLayout(pressStart);
        promptLayout.Align.X = 0.5f;
        promptLayout.Margin.Top = PressStart.Top - SelectorTop;
        const NodeID promptText = FieldText(tree, pressStart, PressStart, strings[0]);
        tree.Add<Animation>(promptText, Animation{ .Clip = GetPulse(), .AtEnd = Animation::Ending::Loop });
        tree.EditTransform(pressStart).Opacity = 0.f;
        texts = { promptText, legal, credits };
        SetFont();
    }

    void PressStartScene::Prepare(FrontEnd& frontEnd)
    {
        if (black::FrontEndState* const state = black::FrontEndState::Get())
        {
            state->Film = Film;
            state->LoopFilm = 1;
        }
        frontEnd.AllowAttractMode = 1;
        played = 0.f;
        if (!interface::MenuTiming::HasAnimations())
        {
            // Run through at once, its sounds with it.
            played = OpenedAt;
            openSounded = true;
            Play(black::FrontEnd::Sound::Expand);
        }
    }

    void PressStartScene::Update(const scene::FrameTime& time, scene::SceneInput&)
    {
        if (!hasFont)
        {
            SetFont();
        }
        for (GameStringText& text : strings)
        {
            text.Refresh(GetNodes());
        }
        ShowSelector();
        ShowRulers();
        // Main's frame 124 shows it.
        const float opacity = played >= OpenedAt || released ? 1.f : 0.f;
        if (GetNodes().GetTransform(pressStart).Opacity != opacity)
        {
            GetNodes().EditTransform(pressStart).Opacity = opacity;
        }
        if (released)
        {
            played += interface::MenuTiming::HasAnimations() ? MovieMilliseconds(time.Delta) : ClosedAt;
            return;
        }
        const FrontEnd* const frontEnd = FrontEnd::Get();
        if (!frontEnd || frontEnd->PageState != FrontEnd::RunningPage)
        {
            return;
        }
        if (!interface::MenuTiming::HasAnimations())
        {
            played = std::max(played, OpenedAt);
            return;
        }
        // The title screen's boost runs through the opening's hold, once the rulers have
        // parted, never their motion.
        const bool holding = played >= static_cast<float>(Rest.Frame) * FrameMilliseconds && played < OpenedAt;
        played += MovieMilliseconds(time.Delta, holding && frontEnd->Leaving == 0 && frontEnd->GetRequested().empty());
        if (!openSounded && played >= OpenSoundAt)
        {
            openSounded = true;
            Play(black::FrontEnd::Sound::Expand);
        }
    }

    void PressStartScene::FrontEndUpdate(FrontEnd& frontEnd)
    {
        if (released || played < OpenedAt)
        {
            return;
        }
        if (!listening)
        {
            const GPointer<const char> zero = NativeParameters(frontEnd);
            if (!zero || !black::FrontEnd::ListenForPlayer)
            {
                return;
            }
            listening = true;
            black::FrontEnd::ListenForPlayer(zero);
            StartPromptChanged listeningEvent;
            GetRuntime().GetEvents().Publish(listeningEvent);
            Logger::Debug("ui: PressStart: listening");
            return;
        }
        if (started || frontEnd.Input != black::MenuInput::Confirm)
        {
            return;
        }
        const GPointer<const char> zero = NativeParameters(frontEnd);
        if (!zero || !black::FrontEnd::StartBootCheckProfile)
        {
            return;
        }
        started = true;
        Play(black::FrontEnd::Sound::Proceed);
        black::FrontEnd::StartBootCheckProfile(zero);
        StartPromptChanged startedEvent;
        startedEvent.Current = StartPromptChanged::Stage::CheckingProfile;
        GetRuntime().GetEvents().Publish(startedEvent);
        Logger::Debug("ui: PressStart: started");
    }

    bool PressStartScene::Release()
    {
        // Let go before its last 10 frames, it is gone at once, as the front end has it.
        if (!PlaysOut(std::min(played, OpenedAt) / FrameMilliseconds, MainFrames))
        {
            return false;
        }
        released = true;
        played = interface::MenuTiming::HasAnimations() ? 0.f : ClosedAt;
        Play(black::FrontEnd::Sound::Collapse);
        return true;
    }

    bool PressStartScene::IsPlayedOut() const
    {
        return released && played >= ClosedAt;
    }

    void PressStartScene::ShowSelector()
    {
        // Main's frame 124 plays it, from its next frame, until it stops open, drawn between
        // frames; Main's frame 125, as the page is let go, sends it to its last, which shows
        // nothing.
        float frame = 0.f;
        if (!released && played >= OpenedAt)
        {
            frame = interface::MenuTiming::HasAnimations() ? (played - OpenedAt) / FrameMilliseconds : ButtonSelector::OpenFrame;
        }
        frame = std::min(frame, ButtonSelector::OpenFrame);
        const ButtonSelector* const drawnSelector = std::as_const(GetNodes()).GetComponent<ButtonSelector>(selector);
        if (drawnSelector && drawnSelector->Frame != frame)
        {
            GetNodes().Edit<ButtonSelector>(selector)->Frame = frame;
        }
    }

    void PressStartScene::ShowRulers()
    {
        // Main's frame on the movie's clock, drawn between frames: before the page runs, its
        // first; let go, its closing's.
        const float elapsedFrames = std::max(played, 0.f) / FrameMilliseconds;
        const float frame = released ? static_cast<float>(ReleasedFrame) + elapsedFrames : std::min(elapsedFrames, static_cast<float>(ReleasedFrame - 1));
        const float whole = std::floor(frame);
        const RulerKey from = RulersAt(static_cast<std::uint32_t>(whole));
        const RulerKey to = RulersAt(static_cast<std::uint32_t>(whole) + 1);
        const float u = frame - whole;
        // From where they rest, as the frame lays them out.
        const std::array<float, 2> across = { from.Right + (to.Right - from.Right) * u - Rest.Right, from.Left + (to.Left - from.Left) * u - Rest.Left };
        NodeTree& tree = GetNodes();
        for (std::size_t index = 0; index < rulers.size(); index++)
        {
            const float x = across[index] - railEdges[index];
            if (tree.GetTransform(rulers[index]).Translation.X != x)
            {
                tree.EditTransform(rulers[index]).Translation.X = x;
            }
        }
        // Between the rails, in the frame, as Main's mask (d163) cuts what it covers: the
        // rulers stay over it.
        const float left = across[1];
        const float right = RailSpan + across[0];
        const Rect between = { left, -Stage.Y, std::max(right - left, 0.f), 3.f * Stage.Y };
        for (const NodeID revealedNode : revealed)
        {
            if (tree.GetTransform(revealedNode).Clip != between)
            {
                tree.EditTransform(revealedNode).Clip = between;
            }
        }
    }

    bool PressStartScene::SetFont()
    {
        const GPointer<const Font> font = GetMenuFont();
        if (!font)
        {
            return false;
        }
        for (const NodeID node : texts)
        {
            if (Text* const text = GetNodes().Edit<Text>(node))
            {
                text->Font = font.GetAddress();
            }
        }
        hasFont = true;
        return true;
    }
}
