#include "Simulation.hpp"
#include "RetailStep.hpp"
#include "physics/Debris.hpp"
#include "physics/Physics.hpp"
#include "timing/FrameClock.hpp"
#include "timing/SoundCountdown.hpp"
#include "weapons/WeaponTiming.hpp"
#include <blackout/Context.hpp>

namespace simulation
{
    namespace
    {
        using MovementSpeed = RetailStep<0x1CC672>;

        void easeMovement(X86Context& cpu)
        {
            cpu.xmm[1].f[0] *= FrameClock::share();
        }
    }

    bool Simulation::start(const blackout::ModAPI& api, const blackout::GuestProbes& probes, const blackout::WeaponEvents& weapons)
    {
        return FrameClock::start(api) && SoundCountdown::start(api) && Physics::start(api) && Debris::start(api, probes) &&
               WeaponTiming::start(api, weapons) && MovementSpeed::install<easeMovement>(api);
    }
}
