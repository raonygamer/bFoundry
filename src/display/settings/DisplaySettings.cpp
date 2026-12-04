#include "DisplaySettings.hpp"
#include "../camera/CameraLens.hpp"
#include "GameBrightness.hpp"
#include <algorithm>
#include <array>
#include <blackout/PreferenceStrings.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstdio>

namespace display
{
    namespace
    {
        constexpr std::array s_Modes{ "fullscreen", "borderless", "windowed" };
        constexpr std::array s_Limits{ 30, 60, 75, 90, 120, 144, 165, 240, 360, 1, 0 };
        using enum blackout::PreferenceType;
        constexpr blackout::Preference s_Defaults[]{
            { "width", Integer, 0 }, { "height", Integer, 0 }, { "render_percent", Integer, 100 }, { "fps_cap", Integer, 1 }, { "vsync", Boolean, 1 }, { "hdr_output", Boolean, 1 }
        };

        int cycle(int index, int step, int count)
        {
            return (index + count + step % count) % count;
        }
    }

    DisplaySettings DisplaySettings::s_Instance;

    bool DisplaySettings::publish(const blackout::ModAPI& api)
    {
        auto& self = s_Instance;
        blackout::ServiceRef<blackout::Preferences> prefs(api, blackout::PreferencesService);
        blackout::ServiceRef<blackout::PreferenceStrings> strings(api, blackout::PreferenceStringsService);
        if (!prefs || !strings || !blackout::ServiceRef<blackout::Presentation>(api, blackout::PresentationService))
            return false;
        self.m_API = &api;
        auto values = std::to_array(s_Defaults);
        prefs->read(values);
        char monitor[64]{}, mode[32]{};
        strings->read("monitor", monitor);
        strings->read("display_mode", mode);
        self.m_Active.Device = monitor;
        for (std::size_t i = 0; i < s_Modes.size(); ++i)
            if (std::string_view(mode) == s_Modes[i])
                self.m_Active.Mode = static_cast<blackout::WindowMode>(i);
        if (values[0].Value > 0 && values[0].Value <= UINT32_MAX && values[1].Value > 0 && values[1].Value <= UINT32_MAX)
            self.m_Active.Size = { static_cast<unsigned>(values[0].Value), static_cast<unsigned>(values[1].Value) };
        self.m_Scale = static_cast<int>(std::clamp<std::int64_t>(values[2].Value, 20, 200));
        self.m_Limit = static_cast<int>(std::clamp<std::int64_t>(values[3].Value, 0, INT_MAX));
        self.m_VSync = values[4].Value != 0;
        self.m_HDR = values[5].Value != 0;
        begin();
        self.applyFrame();
        self.applyPlacement();
        return api.publishService(Service, &controls());
    }

    void DisplaySettings::begin()
    {
        s_Instance.m_Monitors.refresh();
        s_Instance.m_Pending = s_Instance.m_Active;
    }

    void DisplaySettings::applyPlacement()
    {
        blackout::ServiceRef<blackout::Presentation> host(*m_API, blackout::PresentationService);
        if (host)
        {
            const auto* monitor = m_Monitors.current(m_Active.Device);
            host->placeWindow({ monitor ? monitor->Device.c_str() : nullptr, m_Active.Mode, m_Active.Size.Width, m_Active.Size.Height });
        }
    }

    void DisplaySettings::applyFrame()
    {
        blackout::ServiceRef<blackout::Presentation> host(*m_API, blackout::PresentationService);
        if (host)
            host->configureFrame(m_Scale, m_Limit, m_VSync, m_HDR);
    }

    void DisplaySettings::persist()
    {
        auto values = std::to_array(s_Defaults);
        values[0].Value = m_Active.Size.Width;
        values[1].Value = m_Active.Size.Height;
        values[2].Value = m_Scale;
        values[3].Value = m_Limit;
        values[4].Value = m_VSync;
        values[5].Value = m_HDR;
        blackout::ServiceRef<blackout::Preferences> prefs(*m_API, blackout::PreferencesService);
        blackout::ServiceRef<blackout::PreferenceStrings> strings(*m_API, blackout::PreferenceStringsService);
        if (prefs)
            prefs->write(values);
        if (strings)
        {
            strings->write("display_mode", s_Modes[static_cast<int>(m_Active.Mode)]);
            strings->write("monitor", m_Active.Device.c_str());
        }
    }

    void DisplaySettings::reset()
    {
        m_Active = m_Pending = {};
        m_Scale = 100;
        m_Limit = 1;
        m_VSync = m_HDR = true;
        GameBrightness::set(GameBrightness::Default);
        applyFrame();
        applyPlacement();
        persist();
    }

    const blackout::SettingValues& DisplaySettings::controls()
    {
        static constexpr blackout::SettingValues s_Values{ [](int control, int step, char* text, std::size_t size)
        {
            s_Instance.value(static_cast<Control>(control), step, text, size);
        }, []
        {
            s_Instance.reset();
            CameraLens::controls().reset();
        } };
        return s_Values;
    }

    const blackout::OptionActions& DisplaySettings::actions()
    {
        using enum blackout::OptionCommand;
        static constexpr blackout::OptionActions s_Actions{
            [](blackout::OptionCommand command)
        {
            return command == Apply ? "blackout-display/apply" : "blackout-display/defaults";
        },
            [](blackout::OptionCommand command)
        {
            return command == Defaults || s_Instance.m_Pending != s_Instance.m_Active;
        },
            [](blackout::OptionCommand command)
        {
            if (command == Defaults)
                s_Instance.reset();
            else if (s_Instance.m_Active != s_Instance.m_Pending)
            {
                s_Instance.m_Active = s_Instance.m_Pending;
                s_Instance.applyPlacement();
                s_Instance.persist();
            }
            else
                return false;
            return true;
        }
        };
        return s_Actions;
    }

    void DisplaySettings::value(Control control, int step, char* text, std::size_t size)
    {
        using enum Control;
        auto monitor = m_Monitors.current(m_Pending.Device);
        switch (control)
        {
        case Monitor: {
            auto next = m_Monitors.current(m_Pending.Device, step);
            if (next && next != monitor)
            {
                m_Pending.Device = next->Device;
                m_Pending.Size = {};
            }
            if (next)
                std::snprintf(text, size, next->Primary ? "%d: %ux%u (PRIMARY)" : "%d: %ux%u", next->Number, next->Desktop.Width, next->Desktop.Height);
            else
                std::snprintf(text, size, "PRIMARY");
            return;
        }
        case Mode: {
            auto i = cycle(static_cast<int>(m_Pending.Mode), step, 3);
            m_Pending.Mode = static_cast<blackout::WindowMode>(i);
            constexpr std::array names{ "FULLSCREEN", "BORDERLESS", "WINDOWED" };
            std::snprintf(text, size, "%s", names[i]);
            return;
        }
        case Output: {
            auto res = m_Pending.Size;
            if (!res.Width && monitor)
                res = monitor->Desktop;
            if (step && monitor && !monitor->Modes.empty())
            {
                auto found = std::ranges::find(monitor->Modes, res);
                auto index = found == monitor->Modes.end() ? 0 : static_cast<int>(found - monitor->Modes.begin());
                res = monitor->Modes[cycle(index, step, static_cast<int>(monitor->Modes.size()))];
                m_Pending.Size = res == monitor->Desktop ? Resolution{} : res;
            }
            std::snprintf(text, size, "%ux%u", res.Width, res.Height);
            return;
        }
        case WorldFOV:
        case ModelFOV:
            CameraLens::controls().value(control == WorldFOV ? 0 : 1, step, text, size);
            return;
        case Render: {
            if (step)
                m_Scale = 20 + 5 * cycle((m_Scale - 20) / 5, step, 37);
            auto active = m_Monitors.current(m_Active.Device);
            auto res = !m_Active.Size.Width && active ? active->Desktop : m_Active.Size;
            std::snprintf(text, size, "%d%% (%ux%u)", m_Scale, res.Width * m_Scale / 100, res.Height * m_Scale / 100);
            break;
        }
        case Limit: {
            if (step)
            {
                const auto nearest = std::ranges::min_element(s_Limits, {}, [&](int limit)
                {
                    return std::abs(limit - m_Limit);
                });
                m_Limit = s_Limits[cycle(static_cast<int>(nearest - s_Limits.begin()), step, s_Limits.size())];
            }
            if (m_Limit > 1)
                std::snprintf(text, size, "%d", m_Limit);
            else
                std::snprintf(text, size, "%s", m_Limit ? "REFRESH RATE" : "UNLIMITED");
            break;
        }
        case Brightness: {
            // the game's own setting, saved with its profile
            auto level = GameBrightness::percent();
            if (level < 0)
            {
                std::snprintf(text, size, "-");
                return;
            }
            if (step)
            {
                level = std::clamp(level + step * GameBrightness::Step, 0, 100);
                GameBrightness::set(level);
            }
            std::snprintf(text, size, "%d%%", level);
            return;
        }
        case HDR:
        case VSync: {
            if (control == HDR)
            {
                blackout::ServiceRef<blackout::Presentation> host(*m_API, blackout::PresentationService);
                if (!host || !host->supportsHDR())
                {
                    std::snprintf(text, size, "NOT SUPPORTED");
                    return;
                }
            }
            bool& flag = control == HDR ? m_HDR : m_VSync;
            if (step)
                flag = !flag;
            std::snprintf(text, size, "%s", flag ? "ON" : "OFF");
            break;
        }
        default:
            return;
        }
        if (step)
        {
            applyFrame();
            persist();
        }
    }
}
