#include <blackout/input/motion/GyroSettings.hpp>

#include <blackout/settings/Settings.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string_view>

namespace blackout::input
{
    namespace
    {
        constexpr std::string_view Section = "gyro";

        constexpr std::array<std::string_view, 3> Axes = { "YAW", "ROLL", "WORLD" };
        // None, then brunner::ControllerEvent's extra buttons.
        constexpr std::array<std::string_view, 7> Buttons = { "NONE", "TOUCHPAD", "MISC", "RIGHT PADDLE 1", "LEFT PADDLE 1", "RIGHT PADDLE 2", "LEFT PADDLE 2" };
        constexpr std::array<std::string_view, 2> Activations = { "ALWAYS", "WHILE AIMING" };
        constexpr std::array<std::string_view, 3> Modes = { "OFF WHILE HELD", "ON WHILE HELD", "TOGGLE" };

        // Hundredths up to a tenth, then tenths up to five.
        float stepSensitivity(float value, std::int32_t step)
        {
            const auto hundredths = static_cast<std::int32_t>(std::lround(value * 100.f));
            const std::int32_t index = hundredths < 10 ? hundredths - 1 : 8 + (hundredths + 5) / 10;
            const std::int32_t next = (index + 59 + step % 59) % 59;
            return static_cast<float>(next < 9 ? next + 1 : (next - 8) * 10) * .01f;
        }

        template <class T, std::size_t N>
        std::string_view cycleOption(T& current, std::int32_t step, const std::array<std::string_view, N>& choices)
        {
            constexpr auto Count = static_cast<std::int32_t>(N);
            const std::int32_t index = (static_cast<std::int32_t>(current) + step % Count + Count) % Count;
            current = static_cast<T>(index);
            return choices[index];
        }

        // A button setting, from 0 for none, as GyroOptions keeps it, from -1.
        std::string_view cycleButton(std::int32_t& button, std::int32_t step)
        {
            std::int32_t index = button + 1;
            const std::string_view name = cycleOption(index, step, Buttons);
            button = index - 1;
            return name;
        }
    }

    GyroSettings::GyroSettings(Settings& settings) :
        m_Settings(settings)
    {
        const GyroOptions defaults;
        const auto index = [&](std::string_view name, std::int64_t fallback, std::size_t count)
        {
            return m_Settings.integer(Section, name, fallback, 0, static_cast<std::int64_t>(count) - 1);
        };
        m_Options.Enabled = m_Settings.flag(Section, "gyro_aiming", defaults.Enabled);
        const double sensitivity = m_Settings.real(Section, "gyro_sensitivity", defaults.Sensitivity);
        m_Options.Sensitivity = std::isfinite(sensitivity) ? std::clamp(static_cast<float>(sensitivity), .01f, 5.f) : defaults.Sensitivity;
        m_Options.Rotation = static_cast<GyroOptions::Axis>(index("gyro_axis", 0, Axes.size()));
        m_Options.Button = static_cast<std::int32_t>(index("gyro_button", 0, Buttons.size())) - 1;
        m_Options.ButtonMode = static_cast<GyroOptions::Mode>(index("gyro_button_mode", 0, Modes.size()));
        m_Options.Recenter = static_cast<std::int32_t>(index("gyro_recenter_button", 0, Buttons.size())) - 1;
        m_Options.Activation = static_cast<GyroOptions::Use>(index("gyro_activation", 0, Activations.size()));
        m_Options.Precision = static_cast<std::int32_t>(m_Settings.integer(Section, "gyro_aim_gain", defaults.Precision, 1, 100));
        m_Options.InvertPitch = m_Settings.flag(Section, "gyro_invert_pitch", false);
        m_Options.InvertYaw = m_Settings.flag(Section, "gyro_invert_yaw", false);
        m_Options.InvertRoll = m_Settings.flag(Section, "gyro_invert_roll", false);
        const double zone = m_Settings.real(Section, "gyro_dead_zone", defaults.DeadZone);
        m_Options.DeadZone = std::isfinite(zone) ? static_cast<float>(std::clamp(zone, 0., 2.)) : 0.f;
        save();
    }

    void GyroSettings::save()
    {
        m_Settings.setFlag(Section, "gyro_aiming", m_Options.Enabled);
        m_Settings.setReal(Section, "gyro_sensitivity", m_Options.Sensitivity);
        m_Settings.setInteger(Section, "gyro_axis", static_cast<std::int64_t>(m_Options.Rotation));
        m_Settings.setInteger(Section, "gyro_button", m_Options.Button + 1);
        m_Settings.setInteger(Section, "gyro_button_mode", static_cast<std::int64_t>(m_Options.ButtonMode));
        m_Settings.setInteger(Section, "gyro_recenter_button", m_Options.Recenter + 1);
        m_Settings.setInteger(Section, "gyro_activation", static_cast<std::int64_t>(m_Options.Activation));
        m_Settings.setInteger(Section, "gyro_aim_gain", m_Options.Precision);
        m_Settings.setFlag(Section, "gyro_invert_pitch", m_Options.InvertPitch);
        m_Settings.setFlag(Section, "gyro_invert_yaw", m_Options.InvertYaw);
        m_Settings.setFlag(Section, "gyro_invert_roll", m_Options.InvertRoll);
        m_Settings.setReal(Section, "gyro_dead_zone", m_Options.DeadZone);
    }

    bool GyroSettings::enabled() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_Options.Enabled;
    }

    void GyroSettings::receive(const brunner::ControllerEvent& event)
    {
        using Kind = brunner::ControllerEvent::Kind;
        std::scoped_lock lock(m_Mutex);
        switch (event.Type)
        {
        case Kind::AngularVelocity:
        case Kind::Acceleration:
            if (m_Options.Enabled)
            {
                m_Motion.receive(event.Device, event.Type == Kind::AngularVelocity, event.Reading, event.Nanoseconds, m_Options.DeadZone);
            }
            break;
        case Kind::ExtraButton:
            m_Motion.button(event.Device, event.Value, event.Down);
            break;
        case Kind::Removed:
            m_Motion.disconnect(event.Device);
            break;
        default:
            break;
        }
    }

    CameraTurn GyroSettings::take(std::uint64_t nanoseconds, bool aiming)
    {
        std::scoped_lock lock(m_Mutex);
        return m_Motion.take(m_Options, nanoseconds, aiming);
    }

    void GyroSettings::reset()
    {
        std::scoped_lock lock(m_Mutex);
        m_Options = {};
        m_Motion = {};
        save();
    }

    std::string GyroSettings::value(Control control, std::int32_t step)
    {
        std::scoped_lock lock(m_Mutex);
        const auto toggle = [&](bool& flag)
        {
            if (step != 0)
            {
                flag = !flag;
            }
            return std::string(flag ? "ON" : "OFF");
        };
        std::string text;
        switch (control)
        {
        case Control::Enabled:
            if (step != 0)
            {
                m_Options.Enabled = !m_Options.Enabled;
                m_Motion = {};
            }
            text = m_Options.Enabled ? "ON" : "OFF";
            break;
        case Control::Sensitivity:
            if (step != 0)
            {
                m_Options.Sensitivity = stepSensitivity(m_Options.Sensitivity, step);
            }
            text = std::format("{:.2f}", m_Options.Sensitivity);
            break;
        case Control::DeadZone:
            if (step != 0)
            {
                m_Options.DeadZone = static_cast<float>((static_cast<std::int32_t>(std::lround(m_Options.DeadZone * 100.f)) + 201 + step % 201) % 201) * .01f;
            }
            text = std::format("{:.2f}", m_Options.DeadZone);
            break;
        case Control::Activation:
            text = cycleOption(m_Options.Activation, step, Activations);
            break;
        case Control::Precision:
            if (step != 0)
            {
                m_Options.Precision = 1 + (m_Options.Precision - 1 + 100 + step % 100) % 100;
            }
            text = std::format("{}%", m_Options.Precision);
            break;
        case Control::InvertPitch:
            text = toggle(m_Options.InvertPitch);
            break;
        case Control::InvertYaw:
            text = toggle(m_Options.InvertYaw);
            break;
        case Control::InvertRoll:
            text = toggle(m_Options.InvertRoll);
            break;
        case Control::Axis:
            text = cycleOption(m_Options.Rotation, step, Axes);
            break;
        case Control::Button:
            text = cycleButton(m_Options.Button, step);
            break;
        case Control::Mode:
            text = cycleOption(m_Options.ButtonMode, step, Modes);
            break;
        case Control::Recenter:
            text = cycleButton(m_Options.Recenter, step);
            break;
        case Control::Calibrate:
            if (step != 0)
            {
                m_Motion.calibrate();
            }
            text = m_Motion.calibrating() ? "KEEP STILL" : "START";
            break;
        }
        if (step != 0 && control != Control::Calibrate)
        {
            save();
        }
        return text;
    }
}
