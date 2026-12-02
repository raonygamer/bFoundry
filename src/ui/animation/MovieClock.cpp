#include "MovieClock.hpp"
#include "simulation/timing/FrameClock.hpp"
#include <algorithm>
#include <blackout/RetailGameState.hpp>

namespace ui
{
    MovieClock& MovieClock::instance()
    {
        static MovieClock s_Clock;
        return s_Clock;
    }

    void MovieClock::sample()
    {
        using Clock = std::chrono::steady_clock;
        const auto game = *retail::Game::Current;
        const bool playing = game && *retail::World::Current && !game->inFrontend();
        const auto retailDelta = simulation::FrameClock::retailSeconds();
        const auto now = Clock::now();
        const double elapsed = m_Previous == Clock::time_point{} ? retailDelta : std::chrono::duration<double>(now - m_Previous).count();
        m_Previous = now;
        // Frontend timelines can catch up after a slow frame. In-level HUD movies follow the simulation cap.
        m_Fraction += 1000. * std::clamp(elapsed, 0., playing ? std::max(0., double(retailDelta)) : .25);
        m_Milliseconds = static_cast<std::uint32_t>(m_Fraction);
        m_Fraction -= m_Milliseconds;
    }
}
