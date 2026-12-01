#pragma once
#include <blackout/ModAPI.hpp>

namespace cinematics
{
    class Cinematics
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
    };
}
