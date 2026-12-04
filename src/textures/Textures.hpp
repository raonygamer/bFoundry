#pragma once
#include <blackout/ModAPI.hpp>

namespace textures
{
    class Textures
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
    };
}
