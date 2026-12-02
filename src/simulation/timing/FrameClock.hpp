#pragma once
#include "core/retail/GameTimer.hpp"
#include <blackout/ModAPI.hpp>

namespace simulation
{
    using retail::GameTimer;

    class FrameClock
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static float seconds();
        static float retailSeconds();
        static float share();
        static float wholeFrames(float wait, float rest);
    };
}
