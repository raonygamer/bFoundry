#include "MovieClock.hpp"
#include "simulation/timing/FrameClock.hpp"
#include <algorithm>
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>
#include <blackout/RetailGameState.hpp>

namespace ui
{
    std::uint32_t MovieClock::advance()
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
        const auto milliseconds = static_cast<std::uint32_t>(m_Fraction);
        m_Fraction -= milliseconds;
        return milliseconds;
    }

    bool MovieClock::start(const blackout::ModAPI& api)
    {
        static MovieClock s_Clock;
        s_Clock = {};
        static constexpr blackout::GuestProbe s_Tick{ [](X86Context& cpu)
        {
            cpu.eax = s_Clock.advance();
            return true;
        } };
        return s_Tick.publish(api, "MenuTick");
    }
}
