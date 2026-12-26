#include <foundry/input/motion/GyroSettings.hpp>

#include <foundry/settings/Settings.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string_view>

namespace foundry::input
{
    namespace
    {
        constexpr std::string_view Section = "gyro"; ///< Persisted motion options.

        /// Horizontal rotation choices in option order.
        constexpr std::array<std::string_view, 3> Axes = { "YAW", "ROLL", "WORLD" };
        /// None, then foundry::host::ControllerEvent's extra buttons.
        constexpr std::array<std::string_view, 7> Buttons = { "NONE", "TOUCHPAD", "MISC", "RIGHT PADDLE 1", "LEFT PADDLE 1", "RIGHT PADDLE 2", "LEFT PADDLE 2" };
        /// Choices for restricting motion to aimed views.
        constexpr std::array<std::string_view, 2> Activations = { "ALWAYS", "WHILE AIMING" };
        /// Labels for the chosen extra button's behavior.
        constexpr std::array<std::string_view, 3> Modes = { "OFF WHILE HELD", "ON WHILE HELD", "TOGGLE" };

        /// Cycles in hundredths up to a tenth, then tenths up to five.
        ///
        /// @param value Current multiplier.
        /// @param step Signed number of choices to advance.
        /// @return Wrapped sensitivity multiplier.
        float StepSensitivity(float value, std::int32_t step)
        {
            const auto hundredths = static_cast<std::int32_t>(std::lround(value * 100.f));
            const std::int32_t index = hundredths < 10 ? hundredths - 1 : 8 + (hundredths + 5) / 10;
            const std::int32_t next = (index + 59 + step % 59) % 59;
            return static_cast<float>(next < 9 ? next + 1 : (next - 8) * 10) * .01f;
        }

        /// Cycles a menu value through its labels.
        ///
        /// @tparam T Integral or enum selection type.
        /// @tparam N Positive number of choices.
        /// @param current Selection updated in place.
        /// @param step Signed step count.
        /// @param choices Labels in selection order.
        /// @return Borrowed label for the new selection.
        template <class T, std::size_t N>
        std::string_view CycleOption(T& current, std::int32_t step, const std::array<std::string_view, N>& choices)
        {
            constexpr auto Count = static_cast<std::int32_t>(N);
            const std::int32_t index = (static_cast<std::int32_t>(current) + step % Count + Count) % Count;
            current = static_cast<T>(index);
            return choices[index];
        }

        /// Converts the unassigned sentinel to the first menu choice and cycles.
        ///
        /// @param button Extra button index updated in place, with -1 denoting none.
        /// @param step Signed step count.
        /// @return Selected button label or NONE.
        std::string_view CycleButton(std::int32_t& button, std::int32_t step)
        {
            std::int32_t index = button + 1;
            const std::string_view name = CycleOption(index, step, Buttons);
            button = index - 1;
            return name;
        }
    }

    GyroSettings::GyroSettings(Settings& store) :
        settings(store)
    {
        const GyroOptions defaults;
        const auto index = [&](std::string_view name, std::int64_t fallback, std::size_t count)
        {
            return settings.Integer(Section, name, fallback, 0, static_cast<std::int64_t>(count) - 1);
        };
        options.Enabled = settings.Flag(Section, "gyro_aiming", defaults.Enabled);
        const double sensitivity = settings.Real(Section, "gyro_sensitivity", defaults.Sensitivity);
        options.Sensitivity = std::isfinite(sensitivity) ? std::clamp(static_cast<float>(sensitivity), .01f, 5.f) : defaults.Sensitivity;
        options.Rotation = static_cast<GyroOptions::Axis>(index("gyro_axis", 0, Axes.size()));
        options.Button = static_cast<std::int32_t>(index("gyro_button", 0, Buttons.size())) - 1;
        options.ButtonMode = static_cast<GyroOptions::Mode>(index("gyro_button_mode", 0, Modes.size()));
        options.Recenter = static_cast<std::int32_t>(index("gyro_recenter_button", 0, Buttons.size())) - 1;
        options.Activation = static_cast<GyroOptions::Use>(index("gyro_activation", 0, Activations.size()));
        options.Precision = static_cast<std::int32_t>(settings.Integer(Section, "gyro_aim_gain", defaults.Precision, 1, 100));
        options.InvertPitch = settings.Flag(Section, "gyro_invert_pitch", false);
        options.InvertYaw = settings.Flag(Section, "gyro_invert_yaw", false);
        options.InvertRoll = settings.Flag(Section, "gyro_invert_roll", false);
        const double zone = settings.Real(Section, "gyro_dead_zone", defaults.DeadZone);
        options.DeadZone = std::isfinite(zone) ? static_cast<float>(std::clamp(zone, 0., 2.)) : 0.f;
        Save();
    }

    void GyroSettings::Save()
    {
        settings.SetFlag(Section, "gyro_aiming", options.Enabled);
        settings.SetReal(Section, "gyro_sensitivity", options.Sensitivity);
        settings.SetInteger(Section, "gyro_axis", static_cast<std::int64_t>(options.Rotation));
        settings.SetInteger(Section, "gyro_button", options.Button + 1);
        settings.SetInteger(Section, "gyro_button_mode", static_cast<std::int64_t>(options.ButtonMode));
        settings.SetInteger(Section, "gyro_recenter_button", options.Recenter + 1);
        settings.SetInteger(Section, "gyro_activation", static_cast<std::int64_t>(options.Activation));
        settings.SetInteger(Section, "gyro_aim_gain", options.Precision);
        settings.SetFlag(Section, "gyro_invert_pitch", options.InvertPitch);
        settings.SetFlag(Section, "gyro_invert_yaw", options.InvertYaw);
        settings.SetFlag(Section, "gyro_invert_roll", options.InvertRoll);
        settings.SetReal(Section, "gyro_dead_zone", options.DeadZone);
    }

    bool GyroSettings::IsEnabled() const
    {
        std::scoped_lock lock(mutex);
        return options.Enabled;
    }

    void GyroSettings::Receive(const foundry::host::ControllerEvent& event)
    {
        using Kind = foundry::host::ControllerEvent::Kind;
        std::scoped_lock lock(mutex);
        switch (event.Type)
        {
        case Kind::AngularVelocity:
        case Kind::Acceleration:
            if (options.Enabled)
            {
                motion.Receive(event.Device, event.Type == Kind::AngularVelocity, event.Reading, event.Nanoseconds, options.DeadZone);
            }
            break;
        case Kind::ExtraButton:
            motion.Button(event.Device, event.Value, event.Down);
            break;
        case Kind::Removed:
            motion.Disconnect(event.Device);
            break;
        default:
            break;
        }
    }

    CameraTurn GyroSettings::Take(std::uint64_t nanoseconds, bool aiming)
    {
        std::scoped_lock lock(mutex);
        return motion.Take(options, nanoseconds, aiming);
    }

    void GyroSettings::Reset()
    {
        std::scoped_lock lock(mutex);
        options = {};
        motion = {};
        Save();
    }

    std::string GyroSettings::Value(Control control, std::int32_t step)
    {
        std::scoped_lock lock(mutex);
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
                options.Enabled = !options.Enabled;
                motion = {};
            }
            text = options.Enabled ? "ON" : "OFF";
            break;
        case Control::Sensitivity:
            if (step != 0)
            {
                options.Sensitivity = StepSensitivity(options.Sensitivity, step);
            }
            text = std::format("{:.2f}", options.Sensitivity);
            break;
        case Control::DeadZone:
            if (step != 0)
            {
                options.DeadZone = static_cast<float>((static_cast<std::int32_t>(std::lround(options.DeadZone * 100.f)) + 201 + step % 201) % 201) * .01f;
            }
            text = std::format("{:.2f}", options.DeadZone);
            break;
        case Control::Activation:
            text = CycleOption(options.Activation, step, Activations);
            break;
        case Control::Precision:
            if (step != 0)
            {
                options.Precision = 1 + (options.Precision - 1 + 100 + step % 100) % 100;
            }
            text = std::format("{}%", options.Precision);
            break;
        case Control::InvertPitch:
            text = toggle(options.InvertPitch);
            break;
        case Control::InvertYaw:
            text = toggle(options.InvertYaw);
            break;
        case Control::InvertRoll:
            text = toggle(options.InvertRoll);
            break;
        case Control::Axis:
            text = CycleOption(options.Rotation, step, Axes);
            break;
        case Control::Button:
            text = CycleButton(options.Button, step);
            break;
        case Control::Mode:
            text = CycleOption(options.ButtonMode, step, Modes);
            break;
        case Control::Recenter:
            text = CycleButton(options.Recenter, step);
            break;
        case Control::Calibrate:
            if (step != 0)
            {
                motion.Calibrate();
            }
            text = motion.IsCalibrating() ? "KEEP STILL" : "START";
            break;
        }
        if (step != 0 && control != Control::Calibrate)
        {
            Save();
        }
        return text;
    }
}
