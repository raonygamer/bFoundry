#pragma once
#include <blackout/ModAPI.hpp>

namespace textures
{
    class Library;
}

namespace textures
{
    class Textures
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        // null while stopped; asked on the render thread
        static Library* library();
    };
}
