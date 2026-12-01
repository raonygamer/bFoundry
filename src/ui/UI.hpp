#pragma once
#include <blackout/ModAPI.hpp>

namespace ui
{
    class UI
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
    };
}
