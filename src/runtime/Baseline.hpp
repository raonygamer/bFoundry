#pragma once
#include <blackout/ModAPI.hpp>

namespace runtime
{
    class Baseline
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void event(const blackout::EventInfo* event);
        static void stop();
    };
}
