#pragma once
#include <blackout/ModAPI.hpp>

namespace input
{
    class Input
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void event(const blackout::EventInfo& info);
        static void stop();
    };
}
