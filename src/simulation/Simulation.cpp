#include "Simulation.hpp"
#include "physics/Debris.hpp"
#include "physics/Physics.hpp"
#include "timing/FrameClock.hpp"
#include "weapons/WeaponTiming.hpp"
#include <blackout/Context.hpp>
#include <blackout/GuestProbe.hpp>

namespace simulation
{
    bool Simulation::start(const blackout::ModAPI& api, const blackout::WeaponEvents& weapons)
    {
        static constexpr blackout::GuestProbe s_Movement{ [](X86Context& cpu)
        {
            cpu.xmm[1].f[0] *= FrameClock::share();
            return true;
        } };
        return FrameClock::start(api) && Physics::start(api) && Debris::start(api) &&
               WeaponTiming::start(api, weapons) && s_Movement.publish(api, "MoveEase");
    }
}
