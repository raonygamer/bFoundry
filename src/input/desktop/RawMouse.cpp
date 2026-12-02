#include "RawMouse.hpp"
#include "DesktopWindow.hpp"
#include "input/controls/ActiveDevice.hpp"
#include <algorithm>
#include <cwctype>
#include <string>

namespace input
{
    RawMouse RawMouse::s_Instance;

    void RawMouse::start(const blackout::GamepadSource& gamepads)
    {
        s_Instance.m_Gamepads = &gamepads;
    }

    void RawMouse::forget(HANDLE device)
    {
        s_Instance.m_Sources.erase(device);
    }

    blackout::PointerOrigin RawMouse::source(HANDLE device)
    {
        if (!device)
            return blackout::PointerOrigin::Unknown;
        if (auto it = m_Sources.find(device); it != m_Sources.end())
            return it->second;
        UINT length{};
        blackout::PointerOrigin result = blackout::PointerOrigin::Unknown;
        if (GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, nullptr, &length) == 0 && length && length < 32768)
        {
            std::wstring path(length, L'\0');
            if (GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, path.data(), &length) != UINT(-1))
            {
                std::ranges::transform(path, path.begin(), [](wchar_t ch)
                {
                    return static_cast<wchar_t>(std::towupper(ch));
                });
                const auto identifier = [&](std::wstring_view usb, std::wstring_view bluetooth)
                {
                    auto pos = path.find(usb);
                    if (pos != path.npos)
                        pos += usb.size();
                    else if ((pos = path.find(bluetooth)) != path.npos)
                        pos += bluetooth.size();
                    else
                        return 0u;
                    const auto end = (std::min)(path.size(), path.find_first_not_of(L"0123456789ABCDEF", pos));
                    if (end - pos < 4)
                        return 0u;
                    // Bluetooth HID includes the vendor ID source before the four vendor digits.
                    return static_cast<unsigned>(std::wcstoul(path.c_str() + end - 4, nullptr, 16));
                };
                const auto vendor = identifier(L"VID_", L"VID&"), product = identifier(L"PID_", L"PID&");
                if (vendor && product)
                    result = m_Gamepads->hasTouchpad(vendor, product) ? blackout::PointerOrigin::Gamepad : blackout::PointerOrigin::Mouse;
            }
        }
        return m_Sources.emplace(device, result).first->second;
    }

    void RawMouse::receive(HRAWINPUT handle)
    {
        RAWINPUT ri;
        UINT size = sizeof(ri);
        if (GetRawInputData(handle, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == UINT(-1))
            return;
        if (ri.header.dwType != RIM_TYPEMOUSE)
            return;
        const RAWMOUSE& m = ri.data.mouse;
        if (!m.lLastX && !m.lLastY && !m.usButtonFlags)
            return;
        {
            blackout::PointerPacket packet{ s_Instance.source(ri.header.hDevice) };
            packet.MotionOrWheel = m.lLastX || m.lLastY || (m.usButtonFlags & (RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL));
            for (unsigned i = 0; i < 5; ++i)
            {
                packet.Down |= ((m.usButtonFlags >> (2 * i)) & 1u) << i;
                packet.Up |= ((m.usButtonFlags >> (2 * i + 1)) & 1u) << i;
            }
            const auto route = ActiveDevice::service().pointer(packet);
            if (route.DeviceChanged)
                DesktopWindow::refresh();
            if (!route.Forward)
                return;
        }
        const int notch = (m.usButtonFlags & RI_MOUSE_WHEEL) ? (SHORT(m.usButtonData) > 0 ? 1 : -1) : 0;
        DesktopWindow::motion(!(m.usFlags & MOUSE_MOVE_ABSOLUTE), m.lLastX, m.lLastY, notch);
    }
}
