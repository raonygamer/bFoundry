#pragma once
#include <blackout/ModAPI.hpp>

namespace simulation
{
    class SoundCountdown
    {
    public:
        static bool start(const blackout::ModAPI& api);
    };
}
