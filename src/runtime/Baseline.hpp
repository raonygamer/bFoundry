#pragma once
#include <blackout/GuestProbe.hpp>

namespace runtime
{
    class Baseline
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::GuestProbes& probes);
        static void event(const blackout::EventInfo* event);
        static void stop();
    };
}
