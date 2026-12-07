#include "PressStartScene.hpp"

#include "MovieStage.hpp"

#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/components/ButtonSelector.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <cstdint>

namespace foundry::ui::screens
{
    namespace
    {
        using fixes::layout::FrontEnd;
        using namespace scene;

        // The logo, its halves side by side on the texture page's two halves, the left one
        // below: the movie's Main at (320.45, 240.7) on the stage, the logo at (-192, -131)
        // in it, its halves centred 128 either side.
        constexpr Point LogoHalf = { 256.f, 128.f };
        constexpr Point LogoLeft = { 58.45f, 71.7f };
        constexpr Point LogoRight = { 314.45f, 71.7f };
        constexpr Rect LogoLeftUV = { 0.f, 0.5f, 1.f, 0.5f };
        constexpr Rect LogoRightUV = { 0.f, 0.f, 1.f, 0.5f };

        // A text field of the movie's, as the stage places its bounds, which run 2 past its
        // origin's left and top: its text set FieldInset in, laid out across the bounds less
        // the inset at either side.
        struct Field
        {
            std::string_view Name;
            Rect Bounds;
            float Size;
            Colour Tint;
            bool Wraps;
        };

        // In Main at (-1, 110), then (1, -12), the field at (-187, 2), its bounds 379 wide:
        // one line.
        constexpr Field PressStart = { "FE_PRESSSTARTTOBEGIN", { 131.45f, 338.7f, 379.f, 31.35f }, 15.f, shaded(0xFF6F917C), false };
        // PRESS START's pulse, its sprite's 30 frames, looped: each frame's colour transform,
        // the same on red, green and blue, by frame as the movie keys it, toward white and
        // back; the last frames hold it as it is. Apt adds to colours it draws at half
        // intensity.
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

        // The selector behind PRESS START: Main's ButtonSelector at (3.75, 110.15), its box,
        // open, from (-176, -13) in it, 350 by 26.
        constexpr Point SelectorCorner = { 148.2f, 337.85f };
        constexpr Point SelectorSize = { 350.f, 26.f };

        // In Main at (0, 193.55), the field at (-255, -22), its bounds 514.95 wide: wraps,
        // as many lines as its height shows.
        constexpr Field Legal = { "FE_LEGALSCREENTEXT", { 63.45f, 410.25f, 514.95f, 40.8f }, 14.f, Shaded, true };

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
                multiply.Keys.push_back({ time, static_cast<float>(Pulse[frame].Multiply) / 255.f, Curve::Step });
                add.Keys.push_back({ time, static_cast<float>(Pulse[frame].Add) / 255.f * Shaded[0], Curve::Step });
            }
            clip->Tracks.push_back(std::move(multiply));
            clip->Tracks.push_back(std::move(add));
            return clip;
        }

        NodeID logoHalf(NodeTree& tree, NodeID stage, std::string_view name, bjit::Address texture, Point corner, const Rect& uv)
        {
            const NodeID made = placed(tree, stage, name, corner, LogoHalf);
            tree.add<Image>(made, Image{ .ID = texture, .UV = uv, .Tint = Shaded });
            return made;
        }

        // The field's text node, its string shown by text.
        NodeID field(NodeTree& tree, NodeID stage, const Field& field, GameStringText& text)
        {
            const Point bounds = { field.Bounds.Width, field.Bounds.Height };
            const NodeID made = placed(tree, stage, field.Name, { field.Bounds.X, field.Bounds.Y }, bounds);
            const NodeID node = tree.create(made, "text");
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

        logoHalf(tree, stage, "logo left", texture, LogoLeft, LogoLeftUV);
        logoHalf(tree, stage, "logo right", texture, LogoRight, LogoRightUV);
        m_Selector = placed(tree, stage, "selector", SelectorCorner, SelectorSize);
        tree.add<ButtonSelector>(m_Selector, ButtonSelector{ .Frame = 0.f, .Lines = Shaded });
        const NodeID pressStart = field(tree, stage, PressStart, m_Strings[0]);
        tree.add<Animation>(pressStart, Animation{ .Clip = pulse(), .AtEnd = Animation::Ending::Loop });
        m_PressStart = tree.parent(pressStart);
        tree.editTransform(m_PressStart).Opacity = 0.f;
        m_Texts = { pressStart, field(tree, stage, Legal, m_Strings[1]) };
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
        const bool opening = m_Played < OpenedAt;
        m_Played += movieMilliseconds(time.Delta, opening && frontEnd->Leaving == 0 && frontEnd->requested().empty());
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
        // Main's frame 124 plays it, from its next frame, until it stops open; Main's frame
        // 125, as the page is let go, sends it to its last, which shows nothing.
        float frame = 0.f;
        if (!m_Released && m_Played >= OpenedAt)
        {
            frame = interface::MenuTiming::animations() ? std::floor((m_Played - OpenedAt) / FrameMilliseconds) : ButtonSelector::OpenFrame;
        }
        frame = std::min(frame, ButtonSelector::OpenFrame);
        const ButtonSelector* const selector = std::as_const(nodes()).get<ButtonSelector>(m_Selector);
        if (selector && selector->Frame != frame)
        {
            nodes().edit<ButtonSelector>(m_Selector)->Frame = frame;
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
