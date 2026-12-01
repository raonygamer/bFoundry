#pragma once
#include <blackout/ModAPI.hpp>

namespace display
{
    class DisplayMenu
    {
    public:
        static bool publish(const blackout::ModAPI& api);
    };
}
