#pragma once
#include <blackout/GamepadSource.hpp>
#include <blackout/InputActivity.hpp>
#include <map>
#include <windows.h>

namespace input
{
    class RawMouse
    {
    public:
        static void start(const blackout::GamepadSource& gamepads);
        static void forget(HANDLE device);
        static void receive(HRAWINPUT handle);

    private:
        static RawMouse s_Instance;
        const blackout::GamepadSource* m_Gamepads{};
        std::map<HANDLE, blackout::PointerOrigin> m_Sources;
        blackout::PointerOrigin source(HANDLE device);
    };
}
