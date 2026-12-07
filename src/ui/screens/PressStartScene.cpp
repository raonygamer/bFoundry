#include "PressStartScene.hpp"

#include "MovieStage.hpp"

#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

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
        using fixes::layout::FrontEnd;
        using namespace scene;

        // The screen is laid out across from the stage's centre, where the movie placed its
        // pieces by hand, a few units off it; down, it keeps the movie's places.

        // The logo, its halves side by side on the texture page's two halves, the left one
        // below, centred, at the movie's height.
        constexpr Point LogoHalf = { 256.f, 128.f };
        constexpr float LogoTop = 71.7f;
        constexpr Rect LogoLeftUV = { 0.f, 0.5f, 1.f, 0.5f };
        constexpr Rect LogoRightUV = { 0.f, 0.f, 1.f, 0.5f };

        // A text field of the movie's, its bounds centred, their top where the stage has it,
        // 2 above its origin: its text set FieldInset in, laid out across the bounds less the
        // inset at either side.
        struct Field
        {
            std::string_view Name;
            float Top;
            Point Bounds;
            float Size;
            Colour Tint;
            bool Wraps;
        };

        // In Main at (-1, 110), then (1, -12), the field at (-187, 2), its bounds 379 wide:
        // one line.
        constexpr Field PressStart = { "FE_PRESSSTARTTOBEGIN", 338.7f, { 379.f, 31.35f }, 15.f, shaded(0xFF6F917C), false };
        // PRESS START's pulse, its sprite's 30 frames, looped: each frame's colour transform,
        // the same on red, green and blue, by frame as the movie keys it, toward white and
        // back, drawn between frames; the last frames hold it as it is. Apt adds to colours
        // it draws at half intensity.
        constexpr std::size_t PulseFrames = 30;

        struct PulseKey
        {
            std::uint8_t Multiply, Add;
        };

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

        // The rulers, which part over the opening to frame the screen and close as it ends:
        // where Main's frames put them across, by its ruler_ line 2 (d1), standing on the
        // right, and its Rolling number& bar (d146), on the left, each holding until the
        // next key, each as the movie has it (RulerType). Laid out from where the last key
        // of their opening rests them, their rails RailSpan apart, centred, as the movie
        // has them to within a unit, their rails' middles at the stage's.
        struct RulerKey
        {
            std::uint16_t Frame;
            float Right, Left;
        };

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
        constexpr RulerKey Rest = RulerKeys[19];
        constexpr float RailSpan = 505.375f;
        static_assert(Rest.Frame == 24);
        // The frame the page is let go at, from which its closing plays.
        constexpr std::uint16_t ReleasedFrame = 125;

        // Where Main's frame puts the rulers: its last key's places, held until the next.
        RulerKey rulersAt(std::uint32_t frame) noexcept
        {
            const RulerKey* key = &RulerKeys.front();
            for (const RulerKey& next : RulerKeys)
            {
                if (next.Frame > frame)
                {
                    break;
                }
                key = &next;
            }
            return *key;
        }

        RulerBlueprint ruler(RulerType type)
        {
            RulerBlueprint made;
            made.Type = type;
            made.Tint = shaded(0xFFB7C2B0);
            return made;
        }

        // The selector behind PRESS START: Main's ButtonSelector at (3.75, 110.15), its box,
        // open, from (-176, -13) in it, 350 by 26, centred; its lines run to the rails.
        constexpr float SelectorTop = 337.85f;
        constexpr Point SelectorBox = { 350.f, 26.f };

        // In Main at (0, 193.55), the field at (-255, -22), its bounds 514.95 wide: wraps,
        // as many lines as its height shows.
        constexpr Field Legal = { "FE_LEGALSCREENTEXT", 410.25f, { 514.95f, 40.8f }, 14.f, Shaded, true };
        // Under it, as many lines down as it takes, the runner's and the runtime's versions.
        constexpr float CreditSize = 11.f;
        constexpr float CreditSpacing = 2.f;

        // The movie's frame.
        constexpr float FrameMilliseconds = 33.f;
        // Where its opening ends: Main's frame 124, whose script listens for the start press.
        constexpr float OpenedAt = 124.f * FrameMilliseconds;
        // SNDOpen plays its sound 9 frames after the page starts it (gotoAndPlay(2), the
        // sound on frame 10).
        constexpr float OpenSoundAt = 9.f * FrameMilliseconds;
        // Its closing, Main's frames 125 to 131.
        constexpr float ClosedAt = 7.f * FrameMilliseconds;
        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode once left idle.
        constexpr std::uint32_t Film = 2;

        // A native's parameters, each "0" as the movie sets them: where the front end keeps
        // them, which no call of a page's script waits on.
        GPointer<const char> parameters(FrontEnd& frontEnd)
        {
            if (frontEnd.CallPending != 0)
            {
                return nullptr;
            }
            for (auto& parameter : frontEnd.Parameters)
            {
                parameter[0] = '0';
                parameter[1] = '\0';
            }
            return GPointer<const char>::of(frontEnd.Parameters[0].data());
        }

        std::shared_ptr<const AnimationClip> pulse()
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->Length = static_cast<float>(PulseFrames) * FrameSeconds;
            AnimationTrack multiply{ .Property = AnimatedProperty::ColourMultiply };
            AnimationTrack add{ .Property = AnimatedProperty::ColourAdd };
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

        // A node of size centred across parent, top down.
        NodeID centred(NodeTree& tree, NodeID parent, std::string_view name, float top, Point size)
        {
            const NodeID made = box(tree, parent, name, size);
            Layout& layout = tree.editLayout(made);
            layout.Margin.Top = top;
            layout.Align = { 0.5f, 0.f };
            return made;
        }

        // How the frame's children are drawn, from the bottom: what the rulers reveal, the
        // logo and the legal text; the rulers, whole, where Main's mask left their strips
        // under what it revealed; the selector, its lines over their strips; and PRESS
        // START, which Main has over the selector, revealed as the rest.
        enum Stacking : std::int16_t
        {
            Revealed,
            Rulers,
            Selector,
            Prompt
        };

        // A layer of what the rulers reveal, as wide as the frame, cut as they part.
        NodeID revealed(NodeTree& tree, NodeID frame, Stacking layer)
        {
            const NodeID made = box(tree, frame, "revealed", { RailSpan, Stage.Y });
            Transform& transform = tree.editTransform(made);
            transform.Clip = Rect{};
            transform.Layer = layer;
            return made;
        }

        // A half of the logo at the side align puts it on.
        void logoHalf(NodeTree& tree, NodeID logo, std::string_view name, bjit::Address texture, float align, const Rect& uv)
        {
            const NodeID made = box(tree, logo, name, LogoHalf);
            tree.editLayout(made).Align = { align, 0.f };
            tree.add<Image>(made, Image{ .ID = texture, .UV = uv, .Tint = Shaded });
        }

        // A text node of the field's in parent, as its bounds set it, as tall as its lines,
        // its string shown by text.
        NodeID fieldText(NodeTree& tree, NodeID parent, const Field& field, GameStringText& text)
        {
            const Point bounds = field.Bounds;
            const NodeID node = tree.create(parent, "text");
            Layout& layout = tree.editLayout(node);
            const float width = bounds.X - 2.f * FieldInset.X;
            layout.Width = Length::fixed(width);
            layout.Height = Length::fit();
            layout.Margin.Left = FieldInset.X;
            layout.Margin.Top = FieldInset.Y;
            Text shown{ .Size = field.Size, .Tint = field.Tint, .Align = { 0.5f, 0.f } };
            if (field.Wraps)
            {
                shown.WrapWidth = width;
                shown.MaxHeight = bounds.Y - FieldInset.Y;
            }
            tree.add<Text>(node, std::move(shown));
            text = GameStringText(node, field.Name);
            text.refresh(tree);
            return node;
        }

        // The field's text node, in its bounds.
        NodeID field(NodeTree& tree, NodeID parent, const Field& field, GameStringText& text)
        {
            return fieldText(tree, centred(tree, parent, field.Name, field.Top, field.Bounds), field, text);
        }

        // What runs the game, by name and version.
        std::string credit()
        {
            const std::string_view runner = foundry::runner().RunnerVersion;
            return runner.empty() ? std::format("FOUNDRY {}", FOUNDRY_MOD_VERSION) : std::format("RUNNER {} / FOUNDRY {}", runner, FOUNDRY_MOD_VERSION);
        }
    }

    std::unique_ptr<PageScene> PressStartScene::make(GPointer<const char> movie)
    {
        const bjit::Address texture = texturePage(movie, 0);
        if (texture == 0)
        {
            Logger::warn("ui: PressStart: texture not loaded");
            return nullptr;
        }
        return std::make_unique<PressStartScene>(texture);
    }

    PressStartScene::PressStartScene(bjit::Address texture)
    {
        NodeTree& tree = nodes();
        const NodeID scaled = tree.create(tree.root(), "interface");
        tree.add<CanvasScaler>(scaled, CanvasScaler{ .Reference = Stage });
        const NodeID stage = box(tree, scaled, "stage", Stage);
        tree.editLayout(stage).Align = { 0.5f, 0.5f };
        // The rails' frame, centred on the stage, as high as it: the rest is laid out in it.
        const NodeID frame = centred(tree, stage, "frame", 0.f, { RailSpan, Stage.Y });

        // What the rulers reveal as they part, cut to between their rails.
        m_Revealed = { revealed(tree, frame, Revealed), revealed(tree, frame, Prompt) };
        const NodeID logo = centred(tree, m_Revealed[0], "logo", LogoTop, { 2.f * LogoHalf.X, LogoHalf.Y });
        logoHalf(tree, logo, "logo left", texture, 0.f, LogoLeftUV);
        logoHalf(tree, logo, "logo right", texture, 1.f, LogoRightUV);
        // The legal text, then the credit under its lines, centred as its bounds.
        const NodeID legalStack = tree.create(m_Revealed[0], Legal.Name);
        Layout& legalLayout = tree.editLayout(legalStack);
        legalLayout.Width = Length::fixed(Legal.Bounds.X);
        legalLayout.Height = Length::fit();
        legalLayout.Margin.Top = Legal.Top;
        legalLayout.Align = { 0.5f, 0.f };
        tree.add<Stack>(legalStack, Stack{ .Spacing = CreditSpacing });
        const NodeID legal = fieldText(tree, legalStack, Legal, m_Strings[1]);
        const NodeID credits = tree.create(legalStack, "credit");
        Layout& creditLayout = tree.editLayout(credits);
        creditLayout.Width = Length::fixed(Legal.Bounds.X - 2.f * FieldInset.X);
        creditLayout.Height = Length::fit();
        creditLayout.Margin.Left = FieldInset.X;
        tree.add<Text>(credits, Text{ .Value = credit(), .Size = CreditSize, .Tint = Shaded, .Align = { 0.5f, 0.f } });

        // Each ruler's point stands at the frame's edge on its side, its rail's edge on it,
        // its rail's middle at the frame's.
        constexpr std::array<RulerType, 2> Types = { RulerType::Line, RulerType::RollingBar };
        for (std::size_t index = 0; index < Types.size(); index++)
        {
            const RulerBlueprint blueprint = ruler(Types[index]);
            const NodeID holder = tree.create(frame, "rulers");
            Layout& layout = tree.editLayout(holder);
            layout.Width = Length::fixed(0.f);
            layout.Height = Length::fixed(0.f);
            layout.Align = { index == 0 ? 1.f : 0.f, 0.5f };
            const Rect rail = blueprint.rail();
            m_RailEdges[index] = blueprint.railEdge();
            Transform& transform = tree.editTransform(holder);
            transform.Translation = { -m_RailEdges[index], -(rail.Y + rail.Height / 2.f) };
            transform.Layer = Rulers;
            blueprint.construct(tree, holder);
            m_Rulers[index] = holder;
        }
        m_Selector = centred(tree, frame, "selector", SelectorTop, { RailSpan, SelectorBox.Y });
        tree.editTransform(m_Selector).Layer = Selector;
        tree.add<ButtonSelector>(m_Selector, ButtonSelector{ .Frame = 0.f, .Lines = Shaded, .BoxWidth = SelectorBox.X });
        const NodeID pressStart = field(tree, m_Revealed[1], PressStart, m_Strings[0]);
        tree.add<Animation>(pressStart, Animation{ .Clip = pulse(), .AtEnd = Animation::Ending::Loop });
        m_PressStart = tree.parent(pressStart);
        tree.editTransform(m_PressStart).Opacity = 0.f;
        m_Texts = { pressStart, legal, credits };
        setFont();
    }

    void PressStartScene::prepare(FrontEnd& frontEnd)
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

    void PressStartScene::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        if (!m_HasFont)
        {
            setFont();
        }
        for (GameStringText& text : m_Strings)
        {
            text.refresh(nodes());
        }
        showSelector();
        showRulers();
        // Main's frame 124 shows it.
        const float opacity = m_Played >= OpenedAt || m_Released ? 1.f : 0.f;
        if (nodes().transform(m_PressStart).Opacity != opacity)
        {
            nodes().editTransform(m_PressStart).Opacity = opacity;
        }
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
        if (!interface::MenuTiming::animations())
        {
            m_Played = std::max(m_Played, OpenedAt);
            return;
        }
        // The title screen's boost runs through the opening's hold, once the rulers have
        // parted, never their motion.
        const bool holding = m_Played >= static_cast<float>(Rest.Frame) * FrameMilliseconds && m_Played < OpenedAt;
        m_Played += movieMilliseconds(time.Delta, holding && frontEnd->Leaving == 0 && frontEnd->requested().empty());
        if (!m_OpenSounded && m_Played >= OpenSoundAt)
        {
            m_OpenSounded = true;
            play(black::FrontEnd::Sound::Expand);
        }
    }

    void PressStartScene::frontEndUpdate(FrontEnd& frontEnd)
    {
        if (m_Released || m_Played < OpenedAt)
        {
            return;
        }
        if (!m_Listening)
        {
            const GPointer<const char> zero = parameters(frontEnd);
            if (!zero || !black::FrontEnd::ListenForPlayer)
            {
                return;
            }
            m_Listening = true;
            black::FrontEnd::ListenForPlayer(zero);
            Logger::info("ui: PressStart: listening");
            return;
        }
        if (m_Started || frontEnd.Input != fixes::layout::MenuInput::Confirm)
        {
            return;
        }
        const GPointer<const char> zero = parameters(frontEnd);
        if (!zero || !black::FrontEnd::StartBootCheckProfile)
        {
            return;
        }
        m_Started = true;
        play(black::FrontEnd::Sound::Proceed);
        black::FrontEnd::StartBootCheckProfile(zero);
        Logger::info("ui: PressStart: started");
    }

    bool PressStartScene::release()
    {
        m_Released = true;
        m_Played = interface::MenuTiming::animations() ? 0.f : ClosedAt;
        play(black::FrontEnd::Sound::Collapse);
        return true;
    }

    bool PressStartScene::playedOut() const
    {
        return m_Released && m_Played >= ClosedAt;
    }

    void PressStartScene::showSelector()
    {
        // Main's frame 124 plays it, from its next frame, until it stops open, drawn between
        // frames; Main's frame 125, as the page is let go, sends it to its last, which shows
        // nothing.
        float frame = 0.f;
        if (!m_Released && m_Played >= OpenedAt)
        {
            frame = interface::MenuTiming::animations() ? (m_Played - OpenedAt) / FrameMilliseconds : ButtonSelector::OpenFrame;
        }
        frame = std::min(frame, ButtonSelector::OpenFrame);
        const ButtonSelector* const selector = std::as_const(nodes()).get<ButtonSelector>(m_Selector);
        if (selector && selector->Frame != frame)
        {
            nodes().edit<ButtonSelector>(m_Selector)->Frame = frame;
        }
    }

    void PressStartScene::showRulers()
    {
        // Main's frame on the movie's clock, drawn between frames: before the page runs, its
        // first; let go, its closing's.
        const float played = std::max(m_Played, 0.f) / FrameMilliseconds;
        const float frame = m_Released ? static_cast<float>(ReleasedFrame) + played : std::min(played, static_cast<float>(ReleasedFrame - 1));
        const float whole = std::floor(frame);
        const RulerKey from = rulersAt(static_cast<std::uint32_t>(whole));
        const RulerKey to = rulersAt(static_cast<std::uint32_t>(whole) + 1);
        const float u = frame - whole;
        // From where they rest, as the frame lays them out.
        const std::array<float, 2> across = { from.Right + (to.Right - from.Right) * u - Rest.Right, from.Left + (to.Left - from.Left) * u - Rest.Left };
        NodeTree& tree = nodes();
        for (std::size_t index = 0; index < m_Rulers.size(); index++)
        {
            const float x = across[index] - m_RailEdges[index];
            if (tree.transform(m_Rulers[index]).Translation.X != x)
            {
                tree.editTransform(m_Rulers[index]).Translation.X = x;
            }
        }
        // Between the rails, in the frame, as Main's mask (d163) cuts what it covers: the
        // rulers stay over it.
        const float left = across[1];
        const float right = RailSpan + across[0];
        const Rect between = { left, -Stage.Y, std::max(right - left, 0.f), 3.f * Stage.Y };
        for (const NodeID revealed : m_Revealed)
        {
            if (tree.transform(revealed).Clip != between)
            {
                tree.editTransform(revealed).Clip = between;
            }
        }
    }

    bool PressStartScene::setFont()
    {
        const GPointer<const Font> font = menuFont();
        if (!font)
        {
            return false;
        }
        for (const NodeID node : m_Texts)
        {
            if (Text* const text = nodes().edit<Text>(node))
            {
                text->Font = font.address();
            }
        }
        m_HasFont = true;
        return true;
    }
}
