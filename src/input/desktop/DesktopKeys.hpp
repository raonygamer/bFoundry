#pragma once
#include <blackout/KeyboardBindings.hpp>
#include <windows.h>

namespace input
{
    class DesktopKeys
    {
    public:
        static const blackout::KeyboardHardware& service();
        static bool held(int key);
        static void setLayout(HKL layout);
        static int position(int virtualKey);
        static void wheel(int notch);
    };
}
