#pragma once
#include <blackout/GuestProbe.hpp>

namespace simulation
{
    class Debris
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::GuestProbes& probes);
    };
}
