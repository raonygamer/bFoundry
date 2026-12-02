#pragma once
#include <blackout/GuestProbe.hpp>
#include <blackout/WeaponEvents.hpp>

namespace simulation
{
    class Simulation
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::GuestProbes& probes, const blackout::WeaponEvents& weapons);
    };
}
