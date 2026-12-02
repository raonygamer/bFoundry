#pragma once
#include <blackout/ModAPI.hpp>

namespace input
{
    class CameraInput
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
    };
}
