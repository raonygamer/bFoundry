#include "MonitorList.hpp"
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <algorithm>
#include <cstdlib>
#include <windows.h>

namespace display
{
    void MonitorList::refresh()
    {
        m_Monitors.clear();
        EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR handle, HDC, LPRECT, LPARAM context) -> BOOL
        {
            MONITORINFOEXA info{};
            info.cbSize = sizeof(info);
            DEVMODEA mode{};
            mode.dmSize = sizeof(mode);
            if (!GetMonitorInfoA(handle, &info) || (!EnumDisplaySettingsA(info.szDevice, ENUM_REGISTRY_SETTINGS, &mode) && !EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)))
                return TRUE;
            Monitor monitor{ info.szDevice, 0, (info.dwFlags & MONITORINFOF_PRIMARY) != 0, { mode.dmPelsWidth, mode.dmPelsHeight }, {} };
            const auto digits = monitor.Device.find_last_not_of("0123456789") + 1;
            monitor.Number = std::atoi(monitor.Device.c_str() + digits);
            for (DWORD i = 0; EnumDisplaySettingsA(info.szDevice, i, &mode); ++i)
                if (mode.dmBitsPerPel >= 32 && mode.dmPelsWidth >= 640)
                    monitor.Modes.push_back({ mode.dmPelsWidth, mode.dmPelsHeight });
            std::ranges::sort(monitor.Modes);
            auto duplicates = std::ranges::unique(monitor.Modes);
            monitor.Modes.erase(duplicates.begin(), duplicates.end());
            reinterpret_cast<MonitorList*>(context)->m_Monitors.push_back(std::move(monitor));
            return TRUE;
        }, reinterpret_cast<LPARAM>(this));
        std::ranges::sort(m_Monitors, {}, &Monitor::Number);
    }

    const Monitor* MonitorList::current(const std::string& device, int step) const
    {
        if (m_Monitors.empty())
            return nullptr;
        auto found = std::ranges::find(m_Monitors, device, &Monitor::Device);
        if (found == m_Monitors.end())
            found = std::ranges::find(m_Monitors, true, &Monitor::Primary);
        const auto count = static_cast<int>(m_Monitors.size());
        int index = found == m_Monitors.end() ? 0 : static_cast<int>(found - m_Monitors.begin());
        return &m_Monitors[(index + count + step % count) % count];
    }
}
