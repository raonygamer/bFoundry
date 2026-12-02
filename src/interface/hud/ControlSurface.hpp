#pragma once
#include <blackout/ControlHUD.hpp>
#include <blackout/HUDLayer.hpp>
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class ControlSurface
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static void geometry();
        static void stop();
    };
}
