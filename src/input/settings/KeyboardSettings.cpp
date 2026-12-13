#include <foundry/input/settings/KeyboardSettings.hpp>

namespace foundry::input
{
    using Format = InputValue::Format;

    const std::array<InputValue, KeyboardSettings::Count> KeyboardSettings::Fields = { {
        { .Name = "mouse_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "mouse_vertical_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "aim_horizontal_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "aim_vertical_sensitivity", .Default = 1., .Display = Format::Sensitivity },
        { .Name = "invert_mouse_x", .Default = 0., .Display = Format::Toggle },
        { .Name = "invert_mouse", .Default = 0., .Display = Format::Toggle },
        { .Name = "hold_aim", .Default = 1., .Display = Format::Toggle },
        { .Name = "walk_speed", .Default = 50., .Display = Format::Percent, .Minimum = 10, .Maximum = 100, .Increment = 5 },
    } };

    KeyboardSettings::KeyboardSettings(Settings& settings) :
        values(settings, "keyboard", Fields)
    {
    }

    void KeyboardSettings::MouseMotion(float& x, float& y, bool aiming) const noexcept
    {
        values.Look(x, y, aiming);
        if (values.On(Control::InvertX))
        {
            x = -x;
        }
        if (values.On(Control::InvertY))
        {
            y = -y;
        }
    }
}
