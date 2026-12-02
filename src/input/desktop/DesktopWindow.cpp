#include "DesktopWindow.hpp"
#include "DesktopHandlers.hpp"
#include "DesktopKeys.hpp"
#include "DesktopText.hpp"
#include "RawMouse.hpp"
#include "input/controls/ActiveDevice.hpp"
#include "input/controls/GamepadSource.hpp"
#include "input/keyboard/KeyboardPad.hpp"
#include "interface/prompts/ControllerArtwork.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include "ui/menu/OptionScenes.hpp"
#include <blackout/GamepadBindings.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/RelativePointer.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/WindowPointer.hpp>
#include <chrono>

namespace input
{
    DesktopWindow DesktopWindow::s_Instance;

    namespace
    {
        std::int64_t milliseconds()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        // RelativePointer consumers request deltas by polling. Drop accumulated motion after a lapse.
        constexpr int s_RelativeTimeoutMS = 250;
    }

    HWND DesktopWindow::handle()
    {
        return s_Instance.m_Window;
    }

    bool DesktopWindow::active()
    {
        const auto window = handle();
        return window && GetForegroundWindow() == window && !DesktopHandlers::showsCursor();
    }

    bool DesktopWindow::keyboard()
    {
        return ActiveDevice::service().keyboardActive();
    }

    bool DesktopWindow::relativeMode()
    {
        const auto previous = s_Instance.m_LastRelative.load();
        return previous && milliseconds() - previous < s_RelativeTimeoutMS;
    }

    bool DesktopWindow::take(std::int32_t& x, std::int32_t& y)
    {
        const auto now = milliseconds();
        const auto previous = s_Instance.m_LastRelative.exchange(now);
        x = s_Instance.m_DX.exchange(0);
        y = s_Instance.m_DY.exchange(0);
        return previous && now - previous < s_RelativeTimeoutMS && (x || y) && active();
    }

    void DesktopWindow::refresh()
    {
        if (auto window = handle())
            PostMessageW(window, WM_SETCURSOR, WPARAM(window), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    }

    void DesktopWindow::setMenu(bool menu)
    {
        if (s_Instance.m_Menu.exchange(menu) == menu)
            return;
        if (menu)
        {
            s_Instance.m_LastRelative = 0;
            s_Instance.m_DX = 0;
            s_Instance.m_DY = 0;
        }
        refresh();
    }

    blackout::PortContext DesktopWindow::context(int port, blackout::GamepadDevice device)
    {
        return { port, device, s_Instance.m_Menu.load(), relativeMode(), DesktopText::active(), port == 0 && active(), DesktopHandlers::blocksGame() };
    }

    blackout::PresentationArea DesktopWindow::area()
    {
        RECT rect{};
        if (!GetClientRect(handle(), &rect))
            return {};
        return blackout::PresentationArea::fit(static_cast<float>(rect.right), static_cast<float>(rect.bottom), s_Instance.m_Raster->dimensions().Aspect);
    }

    bool DesktopWindow::read(float& x, float& y, bool& down)
    {
        POINT point{};
        if (GetForegroundWindow() != handle() || !GetCursorPos(&point) || !ScreenToClient(handle(), &point))
            return false;
        const auto bounds = area();
        if (bounds.Width <= 0 || bounds.Height <= 0)
            return false;
        x = (point.x - bounds.Left) / bounds.Width;
        y = (point.y - bounds.Top) / bounds.Height;
        down = DesktopKeys::held(VK_LBUTTON);
        return true;
    }

    bool DesktopWindow::visible(float& x, float& y, bool& down)
    {
        return s_Instance.m_Menu && keyboard() && !ui::OptionScenes::inputReserved() && !DesktopHandlers::showsCursor() && read(x, y, down);
    }

    void DesktopWindow::confine(bool enabled)
    {
        if (!enabled)
        {
            if (s_Instance.m_Confined)
                ClipCursor(nullptr);
            s_Instance.m_Confined = false;
            return;
        }
        RECT bounds{}, current{};
        if (!GetClientRect(handle(), &bounds))
            return;
        MapWindowPoints(handle(), nullptr, reinterpret_cast<POINT*>(&bounds), 2);
        if (!s_Instance.m_Confined || !GetClipCursor(&current) || !EqualRect(&bounds, &current))
            s_Instance.m_Confined = ClipCursor(&bounds) != FALSE;
    }

    void DesktopWindow::release()
    {
        confine(false);
        s_Instance.m_DX = 0;
        s_Instance.m_DY = 0;
        KeyboardPad::service().suspend();
        DesktopText::clear();
    }

    void DesktopWindow::applyCursor()
    {
        const bool overlay = DesktopHandlers::showsCursor();
        if (overlay || (s_Instance.m_Menu && !relativeMode()))
            confine(false);
        if (!overlay)
        {
            if (!s_Instance.m_Menu || !keyboard())
            {
                SetCursor(nullptr);
                return;
            }
            const auto height = area().Height;
            if (height > 0 && DesktopHandlers::applyCursor(static_cast<unsigned>(height)))
                return;
        }
        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
    }

    void DesktopWindow::motion(bool relative, int x, int y, int notch)
    {
        if (GetForegroundWindow() != handle())
            return;
        if (notch)
            DesktopKeys::wheel(notch);
        if (DesktopHandlers::showsCursor())
            return;
        if (DesktopHandlers::motion(relative ? x : 0, relative ? y : 0))
        {
            confine(true);
            return;
        }
        if (ActiveDevice::desktop())
            refresh();
        const bool playing = relativeMode();
        confine(playing);
        if (!playing)
        {
            if (notch && !ui::OptionScenes::inputReserved())
                s_Instance.m_Wheel += notch;
        }
        else if (relative && !DesktopHandlers::blocksGame())
        {
            s_Instance.m_DX += x;
            s_Instance.m_DY += y;
        }
    }

    bool DesktopWindow::message(void* window, std::uint32_t msg, std::uintptr_t wp, std::intptr_t lp, std::intptr_t* result)
    {
        if (window != handle())
            return false;
        switch (msg)
        {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            if (ui::OptionScenes::inputReserved())
                return false;
            const bool repeated = (lp & (1u << 30)) != 0;
            if (DesktopHandlers::key(static_cast<int>(wp), repeated))
                release();
            else if (repeated || !DesktopHandlers::shortcut(DesktopKeys::position(static_cast<int>(wp))))
                return false;
            *result = 0;
            return true;
        }
        case WM_SYSCOMMAND:
            if ((wp & 0xfff0) == SC_KEYMENU)
            {
                *result = 0;
                return true;
            }
            break;
        case WM_CHAR:
            if (DesktopText::active() && active())
                DesktopText::push(static_cast<unsigned>(wp));
            break;
        case WM_INPUTLANGCHANGE:
            DesktopKeys::setLayout(reinterpret_cast<HKL>(lp));
            break;
        case WM_INPUT_DEVICE_CHANGE:
            RawMouse::forget(reinterpret_cast<HANDLE>(lp));
            break;
        case WM_INPUT:
            RawMouse::receive(reinterpret_cast<HRAWINPUT>(lp));
            break;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE)
                release();
            break;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT)
            {
                applyCursor();
                *result = TRUE;
                return true;
            }
            break;
        }
        return false;
    }

    bool DesktopWindow::start(const blackout::ModAPI& api)
    {
        if (mods::host().Version < 6)
            return true;
        if (mods::host().Version >= 7 && !GamepadSource::publish(api))
            return false;
        blackout::ServiceRef<blackout::GamepadSource> gamepads(api, blackout::GamepadSourceService);
        blackout::ServiceRef<blackout::RasterLayers> raster(api, blackout::RasterLayersService);
        if (!gamepads || !raster || !DesktopHandlers::start(api))
            return false;
        auto& self = s_Instance;
        self.m_Window = static_cast<HWND>(mods::host().Window());
        if (!self.m_Window)
            return false;
        self.m_Raster = &*raster;
        self.m_Gamepads = &*gamepads;
        DesktopKeys::setLayout(GetKeyboardLayout(GetWindowThreadProcessId(handle(), nullptr)));
        RawMouse::start(*gamepads);
        RAWINPUTDEVICE mouse{ 1, 2, RIDEV_DEVNOTIFY, handle() };
        self.m_RawMouseRegistered = RegisterRawInputDevices(&mouse, 1, sizeof(mouse)) != FALSE;
        if (!self.m_RawMouseRegistered)
            api.log("Raw mouse registration failed. Relative camera input is unavailable.");
        static constexpr blackout::WindowPointer s_Window{ setMenu, visible, []
        {
            return s_Instance.m_Wheel.exchange(0);
        } };
        static constexpr blackout::PointerInput s_Pointer{ read, keyboard };
        static constexpr blackout::RelativePointer s_Relative{ take, DesktopHandlers::blocksGame };
        static constexpr blackout::InputPolling s_Poll{ [](int port)
        {
            return s_Instance.m_Gamepads->read(port);
        }, []
        {
            return active() && DesktopKeys::held(VK_LBUTTON) && KeyboardPad::service().ready();
        } };
        static constexpr blackout::GamepadHardware s_Pad{ []
        {
            return s_Instance.m_Gamepads->pressed();
        }, []
        {
            return DesktopKeys::held(VK_ESCAPE);
        }, presentation::ControllerArtwork::physical };
        return api.publishService(blackout::WindowPointerService, &s_Window) && api.publishService(blackout::PointerInputService, &s_Pointer) && api.publishService(blackout::RelativePointerService, &s_Relative) &&
               api.publishService(blackout::InputPollingService, &s_Poll) && api.publishService(blackout::GamepadHardwareService, &s_Pad) &&
               api.publishService(blackout::KeyboardHardwareService, &DesktopKeys::service()) && api.publishService(blackout::TextInputService, &DesktopText::service());
    }

    void DesktopWindow::stop()
    {
        if (!handle())
            return;
        release();
        if (s_Instance.m_RawMouseRegistered)
        {
            RAWINPUTDEVICE mouse{ 1, 2, RIDEV_REMOVE, nullptr };
            RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
            s_Instance.m_RawMouseRegistered = false;
        }
        s_Instance.m_Window = nullptr;
    }
}
