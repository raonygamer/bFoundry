#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/WeaponEvents.hpp>

namespace simulation
{
    class WeaponTiming
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::WeaponEvents& events);
    };
}
