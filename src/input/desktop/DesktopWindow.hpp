#pragma once
#include <atomic>
#include <blackout/GamepadSource.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PresentationArea.hpp>
#include <blackout/RasterLayers.hpp>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace input
{
    class DesktopWindow
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        static bool message(void* window, std::uint32_t msg, std::uintptr_t wp, std::intptr_t lp, std::intptr_t* result);
        static HWND handle();
        static void refresh();
        static void motion(bool relative, int x, int y, int notch);
        static blackout::PortContext context(int port, blackout::GamepadDevice device);

    private:
        static DesktopWindow s_Instance;
        std::atomic<HWND> m_Window{};
        const blackout::GamepadSource* m_Gamepads{};
        const blackout::RasterLayers* m_Raster{};
        std::atomic<bool> m_Menu{};
        std::atomic<int> m_Wheel{}, m_DX{}, m_DY{};
        std::atomic<std::int64_t> m_LastRelative{};
        bool m_Confined{}, m_RawMouseRegistered{};
        static bool active();
        static bool keyboard();
        static bool relativeMode();
        static bool take(std::int32_t& x, std::int32_t& y);
        static bool read(float& x, float& y, bool& down);
        static void setMenu(bool menu);
        static bool visible(float& x, float& y, bool& down);
        static blackout::PresentationArea area();
        static void applyCursor();
        static void release();
        static void confine(bool enabled);
    };
}
