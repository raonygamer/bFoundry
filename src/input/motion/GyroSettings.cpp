#include "GyroSettings.hpp"
#include "input/dualsense/AdaptiveTriggers.hpp"
#include <algorithm>
#include <array>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingValues.hpp>
#include <cmath>
#include <cstdio>

namespace input
{
    namespace
    {
        constexpr std::array s_Axes{ "YAW", "ROLL", "WORLD" };
        constexpr std::array s_Buttons{ "NONE", "TOUCHPAD", "MISC", "RIGHT PADDLE 1", "LEFT PADDLE 1", "RIGHT PADDLE 2", "LEFT PADDLE 2" };
        constexpr std::array s_Activation{ "ALWAYS", "WHILE AIMING" };
        constexpr std::array s_Modes{ "OFF WHILE HELD", "ON WHILE HELD", "TOGGLE" };

        float stepSensitivity(float value, int step)
        {
            const int hundredths = int(std::lround(value * 100));
            const int index = hundredths < 10 ? hundredths - 1 : 8 + (hundredths + 5) / 10;
            const int next = (index + 59 + step % 59) % 59;
            return (next < 9 ? next + 1 : (next - 8) * 10) * .01f;
        }

        auto entries(const GyroOptions& o)
        {
            using enum blackout::PreferenceType;
            return std::array<blackout::Preference, 12>{
                blackout::Preference{ "gyro_aiming", Boolean, o.Enabled }, blackout::Preference::floating("gyro_sensitivity", o.Sensitivity),
                blackout::Preference{ "gyro_axis", Integer, int(o.Rotation) }, blackout::Preference{ "gyro_button", Integer, int(o.Button) },
                blackout::Preference{ "gyro_button_mode", Integer, int(o.ButtonMode) }, blackout::Preference{ "gyro_recenter_button", Integer, int(o.Recenter) },
                blackout::Preference{ "gyro_activation", Integer, int(o.Activation) }, blackout::Preference{ "gyro_aim_gain", Integer, o.Precision },
                blackout::Preference{ "gyro_invert_pitch", Boolean, o.InvertPitch }, blackout::Preference{ "gyro_invert_yaw", Boolean, o.InvertYaw }, blackout::Preference{ "gyro_invert_roll", Boolean, o.InvertRoll }, blackout::Preference::floating("gyro_dead_zone", o.DeadZone)
            };
        }

        template <class T, std::size_t N>
        const char* cycleOption(T& current, int step, const std::array<const char*, N>& choices)
        {
            constexpr int count = int(N);
            const int index = (int(current) + step % count + count) % count;
            current = static_cast<T>(index);
            return choices[index];
        }
    }

    GyroSettings GyroSettings::s_Instance;

    void GyroSettings::load()
    {
        auto values = entries({});
        m_Preferences->read(values);
        m_Options.Enabled = values[0].Value != 0;
        const float sensitivity = float(values[1].asFloat());
        m_Options.Sensitivity = std::isfinite(sensitivity) ? std::clamp(sensitivity, .01f, 5.f) : GyroOptions{}.Sensitivity;
        const auto index = [&](unsigned i, std::size_t count)
        {
            return std::clamp<std::int64_t>(values[i].Value, 0, count - 1);
        };
        m_Options.Rotation = static_cast<GyroOptions::Axis>(index(2, s_Axes.size()));
        m_Options.Button = static_cast<blackout::AuxiliaryButton>(index(3, s_Buttons.size()));
        m_Options.ButtonMode = static_cast<GyroOptions::Mode>(index(4, s_Modes.size()));
        m_Options.Recenter = static_cast<blackout::AuxiliaryButton>(index(5, s_Buttons.size()));
        m_Options.Activation = static_cast<GyroOptions::Use>(index(6, s_Activation.size()));
        m_Options.Precision = static_cast<int>(std::clamp<std::int64_t>(values[7].Value, 1, 100));
        m_Options.InvertPitch = values[8].Value != 0;
        m_Options.InvertYaw = values[9].Value != 0;
        m_Options.InvertRoll = values[10].Value != 0;
        const auto zone = values[11].asFloat();
        m_Options.DeadZone = std::isfinite(zone) ? static_cast<float>(std::clamp(zone, 0., 2.)) : 0.f;
    }

    void GyroSettings::save() const
    {
        const auto values = entries(m_Options);
        m_Preferences->write(values);
    }

    void GyroSettings::reset()
    {
        std::lock_guard lock(m_Mutex);
        m_Options = {};
        m_Motion = {};
        save();
    }

    void GyroSettings::value(Control control, int step, char* text, std::size_t size)
    {
        if (!text || !size)
            return;
        std::lock_guard lock(m_Mutex);
        const char* name = "";
        switch (control)
        {
        case Control::Enabled:
            if (step)
            {
                m_Options.Enabled = !m_Options.Enabled;
                m_Motion = {};
            }
            name = m_Options.Enabled ? "ON" : "OFF";
            break;
        case Control::Sensitivity:
            if (step)
                m_Options.Sensitivity = stepSensitivity(m_Options.Sensitivity, step);
            std::snprintf(text, size, "%.2f", m_Options.Sensitivity);
            break;
        case Control::DeadZone:
            if (step)
                m_Options.DeadZone = ((static_cast<int>(std::lround(m_Options.DeadZone * 100)) + 201 + step % 201) % 201) * .01f;
            std::snprintf(text, size, "%.2f", m_Options.DeadZone);
            break;
        case Control::Activation:
            name = cycleOption(m_Options.Activation, step, s_Activation);
            break;
        case Control::Precision:
            if (step)
                m_Options.Precision = 1 + (m_Options.Precision - 1 + 100 + step % 100) % 100;
            std::snprintf(text, size, "%d%%", m_Options.Precision);
            break;
        case Control::InvertPitch:
        case Control::InvertYaw:
        case Control::InvertRoll: {
            auto& inverted = control == Control::InvertPitch ? m_Options.InvertPitch : control == Control::InvertYaw ? m_Options.InvertYaw
                                                                                                                     : m_Options.InvertRoll;
            if (step)
                inverted = !inverted;
            name = inverted ? "ON" : "OFF";
            break;
        }
        case Control::Axis:
            name = cycleOption(m_Options.Rotation, step, s_Axes);
            break;
        case Control::Button:
            name = cycleOption(m_Options.Button, step, s_Buttons);
            break;
        case Control::Mode:
            name = cycleOption(m_Options.ButtonMode, step, s_Modes);
            break;
        case Control::Recenter:
            name = cycleOption(m_Options.Recenter, step, s_Buttons);
            break;
        case Control::Calibrate:
            if (step)
                m_Motion.calibrate();
            name = m_Motion.calibrating() ? "KEEP STILL" : "START";
            break;
        }
        if (control != Control::Sensitivity && control != Control::Precision && control != Control::DeadZone)
            std::snprintf(text, size, "%s", name);
        if (step && control != Control::Calibrate)
            save();
    }

    const blackout::SettingValues& GyroSettings::controls()
    {
        static constexpr blackout::SettingValues s_Menu{ [](int control, int step, char* text, std::size_t size)
        {
            s_Instance.value(static_cast<Control>(control), step, text, size);
        }, []
        {
            s_Instance.reset();
        } };
        return s_Menu;
    }

    blackout::CameraTurn GyroSettings::take(std::uint64_t ns, bool aiming)
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        return s_Instance.m_Motion.take(s_Instance.m_Options, ns, aiming);
    }

    bool GyroSettings::publish(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::Preferences> prefs(api, blackout::PreferencesService);
        if (!prefs)
            return false;
        auto& self = s_Instance;
        self.m_Preferences = &*prefs;
        self.load();
        static constexpr blackout::ControllerSensors s_Sensors{
            []
        {
            std::lock_guard lock(s_Instance.m_Mutex);
            return s_Instance.m_Options.Enabled;
        },
            [](std::uint32_t id, blackout::PadSensor sensor, blackout::SensorReading v, std::uint64_t ns)
        {
            std::lock_guard lock(s_Instance.m_Mutex);
            if (s_Instance.m_Options.Enabled)
                s_Instance.m_Motion.receive(id, sensor, v, ns, s_Instance.m_Options.DeadZone);
        },
            [](std::uint32_t id, blackout::AuxiliaryButton key, bool down)
        {
            std::lock_guard lock(s_Instance.m_Mutex);
            s_Instance.m_Motion.button(id, key, down);
        },
            [](std::uint32_t id)
        {
            std::lock_guard lock(s_Instance.m_Mutex);
            s_Instance.m_Motion.disconnect(id);
        }
        };
        static constexpr blackout::CameraMotion s_Camera{ [](std::uint64_t ns)
        {
            return take(ns, AdaptiveTriggers::aim().Pressed);
        } };

        return api.publishService(blackout::ControllerSensorsService, &s_Sensors) && api.publishService(blackout::CameraMotionService, &s_Camera) && api.publishService(Service, &controls());
    }
}
