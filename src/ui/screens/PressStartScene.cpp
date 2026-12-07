#include "PressStartScene.hpp"

#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>

#include <algorithm>
#include <cstdint>

namespace foundry::ui::screens
{
    namespace
    {
        using fixes::layout::FrontEnd;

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
}
