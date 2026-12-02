#pragma once
#include <blackout/GamepadBindings.hpp>
#include <blackout/ModAPI.hpp>

namespace input
{
    class GamepadBindingScreen
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static GamepadBindingScreen s_Instance;
        int m_Action{ -1 };
        blackout::GamepadCapture m_Capture;
    };
}
