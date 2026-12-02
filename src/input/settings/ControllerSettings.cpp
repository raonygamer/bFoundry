#include "ControllerSettings.hpp"
#include "../controls/ControllerPorts.hpp"
#include <algorithm>
#include <blackout/ControllerInput.hpp>
#include <blackout/SettingValues.hpp>
#include <cmath>

namespace input
{
    namespace
    {
        constexpr InputValue s_Fields[]{
            { blackout::Preference::floating("controller_sensitivity", 1), InputValue::Format::Sensitivity },
            { blackout::Preference::floating("controller_vertical_sensitivity", 1), InputValue::Format::Sensitivity },
            { blackout::Preference::floating("controller_aim_horizontal_sensitivity", 1), InputValue::Format::Sensitivity },
            { blackout::Preference::floating("controller_aim_vertical_sensitivity", 1), InputValue::Format::Sensitivity },
            { { "invert_controller_x", blackout::PreferenceType::Boolean, 0 }, InputValue::Format::Toggle },
            { { "controller_hold_aim", blackout::PreferenceType::Boolean, 0 }, InputValue::Format::Toggle },
            { { "aim_assist", blackout::PreferenceType::Boolean, 1 }, InputValue::Format::Toggle },
            { blackout::Preference::floating("controller_dead_zone", 0), InputValue::Format::DeadZone },
            { { "rumble_intensity", blackout::PreferenceType::Integer, 100 }, InputValue::Format::Percent, 10, 200, 10 }
        };

        // Remap each axis around the dead zone already applied by the retail game.
        std::int16_t moveDeadZone(std::int16_t value, float zone)
        {
            constexpr float full = 32767.f;
            const float fraction = std::min(std::abs(float(value)) / full, 1.f);
            if (fraction <= zone)
                return 0;
            const float adjusted = (InputValue::RetailDeadZone + (fraction - zone) / (1.f - zone) * (1.f - InputValue::RetailDeadZone)) * full;
            return static_cast<std::int16_t>(std::lround(std::copysign(adjusted, float(value))));
        }
    }

    InputPreferences<ControllerSettings::Control> ControllerSettings::s_Options{ s_Fields };

    const blackout::SettingValues& ControllerSettings::controls()
    {
        static constexpr blackout::SettingValues s_Values{ [](int i, int step, char* text, std::size_t size)
        {
            s_Options.value(i, step, text, size);
        }, []
        {
            s_Options.reset();
        } };
        return s_Values;
    }

    void ControllerSettings::look(float& x, float& y, bool aiming)
    {
        s_Options.look(x, y, aiming);
    }

    bool ControllerSettings::holdAim()
    {
        return s_Options.read(Control::HoldAim).Value != 0;
    }

    bool ControllerSettings::aimAssist()
    {
        return s_Options.read(Control::AimAssist).Value != 0;
    }

    bool ControllerSettings::publish(const blackout::ModAPI& api)
    {
        if (!s_Options.load(api))
            return false;

        static constexpr blackout::ControllerInput s_Response{ [](std::int16_t& lx, std::int16_t& ly, std::int16_t& rx, std::int16_t& ry)
        {
            if (s_Options.read(Control::InvertX).Value)
                rx = std::int16_t(-1 - rx);
            const auto zone = float(s_Options.read(Control::DeadZone).asFloat());
            if (zone > 0 && zone != InputValue::RetailDeadZone)
                for (auto axis : { &lx, &ly, &rx, &ry }) *axis = moveDeadZone(*axis, zone);
        }, look, [](std::uint16_t& left, std::uint16_t& right)
        {
            const auto percent = static_cast<unsigned>(std::clamp<std::int64_t>(s_Options.read(Control::Rumble).Value, 10, 200));
            left = static_cast<std::uint16_t>(std::min(left * percent / 100, 65535u));
            right = static_cast<std::uint16_t>(std::min(right * percent / 100, 65535u));
        }, holdAim, aimAssist };
        return api.publishService(blackout::ControllerInputService, &s_Response) && api.publishService(Service, &controls()) && ControllerPorts::publish(api, s_Response);
    }
}
