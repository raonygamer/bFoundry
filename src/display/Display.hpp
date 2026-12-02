#pragma once
#include <blackout/ModAPI.hpp>

namespace display
{
    class Display
    {
    public:
        static void stop();
        static bool start(const blackout::ModAPI& api);
    };
}
