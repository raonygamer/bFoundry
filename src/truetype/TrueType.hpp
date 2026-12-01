#pragma once
#include <blackout/ModAPI.hpp>

namespace fonts
{
    class TrueType
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        static void event(const blackout::EventInfo& event);
    };
}
