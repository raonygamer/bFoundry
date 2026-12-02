#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/MovieCommands.hpp>

namespace cinematics
{
    class Cinematics
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::MovieCommands& input);
        static void stop();
    };
}
