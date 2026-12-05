#include <blackout/input/settings/ControllerSettings.hpp>

#include <algorithm>
#include <cmath>

namespace blackout::input
{
    using Format = InputValue::Format;

    namespace
    {
        // The axis's value, from a dead zone of zone to the game's, which it then takes off:
        // so that the stick starts to turn where set, and turns as far at the edge.
        std::int16_t moveDeadZone(std::int16_t value, double zone)
        {
            constexpr double Full = 32767.;
            const double fraction = std::min(std::abs(static_cast<double>(value)) / Full, 1.);
            if (fraction <= zone)
            {
                return 0;
            }
            const double adjusted = (InputValue::RetailDeadZone + (fraction - zone) / (1. - zone) * (1. - InputValue::RetailDeadZone)) * Full;
            return static_cast<std::int16_t>(std::lround(std::copysign(adjusted, static_cast<double>(value))));
        }
    }

    const std::array<InputValue, ControllerSettings::Count> ControllerSettings::Fields = { {
        { .Name = "controller_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "controller_vertical_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "controller_aim_horizontal_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "controller_aim_vertical_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "invert_controller_x", .Default = 0., .Display = Format::Toggle },
        { .Name = "controller_hold_aim", .Default = 0., .Display = Format::Toggle },
        { .Name = "aim_assist", .Default = 1., .Display = Format::Toggle },
        { .Name = "controller_dead_zone", .Default = 0., .Display = Format::DeadZone },
        { .Name = "rumble_intensity", .Default = 100., .Display = Format::Percent, .Minimum = 10, .Maximum = 200, .Increment = 10 },
    } };

    ControllerSettings::ControllerSettings(Settings& settings) :
        m_Values(settings, "controller", Fields)
    {
    }

    void ControllerSettings::axes(std::int16_t& leftX, std::int16_t& leftY, std::int16_t& rightX, std::int16_t& rightY) const noexcept
    {
        if (m_Values.on(Control::InvertX))
        {
            rightX = static_cast<std::int16_t>(-1 - rightX);
        }
        const double zone = m_Values.value(Control::DeadZone);
        if (zone > 0. && zone != InputValue::RetailDeadZone)
        {
            for (std::int16_t* axis : { &leftX, &leftY, &rightX, &rightY })
            {
                *axis = moveDeadZone(*axis, zone);
            }
        }
    }

    void ControllerSettings::rumble(std::uint16_t& low, std::uint16_t& high) const noexcept
    {
        const auto percent = static_cast<std::uint32_t>(std::clamp(m_Values.value(Control::Rumble), 10., 200.));
        low = static_cast<std::uint16_t>(std::min(low * percent / 100, 65535u));
        high = static_cast<std::uint16_t>(std::min(high * percent / 100, 65535u));
    }
}
