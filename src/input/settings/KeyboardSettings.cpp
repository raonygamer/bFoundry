#include "KeyboardSettings.hpp"
#include <algorithm>
#include <blackout/PresentationServices.hpp>
#include <blackout/SettingValues.hpp>
#include <cmath>

namespace input
{
    namespace
    {
        constexpr InputValue s_Fields[]{
            { blackout::Preference::floating("mouse_sensitivity", 1), InputValue::Format::Sensitivity },
            { blackout::Preference::floating("mouse_vertical_sensitivity", 1), InputValue::Format::Sensitivity },
            { blackout::Preference::floating("aim_horizontal_sensitivity", 1), InputValue::Format::Sensitivity },
            { blackout::Preference::floating("aim_vertical_sensitivity", 1), InputValue::Format::Sensitivity },
            { { "invert_mouse_x", blackout::PreferenceType::Boolean, 0 }, InputValue::Format::Toggle },
            { { "invert_mouse", blackout::PreferenceType::Boolean, 0 }, InputValue::Format::Toggle },
            { { "hold_aim", blackout::PreferenceType::Boolean, 1 }, InputValue::Format::Toggle },
            { { "walk_speed", blackout::PreferenceType::Integer, 50 }, InputValue::Format::Percent, 10, 100, 5 }
        };

    }

    InputPreferences<KeyboardSettings::Control> KeyboardSettings::s_Options{ s_Fields };

    const blackout::SettingValues& KeyboardSettings::controls()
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

    float KeyboardSettings::walkMultiplier()
    {
        return float(s_Options.read(Control::WalkSpeed).Value) / 100.f;
    }

    void KeyboardSettings::mouseMotion(float& x, float& y, bool aiming)
    {
        s_Options.look(x, y, aiming);
        if (s_Options.read(Control::InvertX).Value)
            x = -x;
        if (s_Options.read(Control::InvertY).Value)
            y = -y;
    }

    bool KeyboardSettings::holdAim()
    {
        return s_Options.read(Control::HoldAim).Value != 0;
    }

    bool KeyboardSettings::publish(const blackout::ModAPI& api)
    {
        if (!s_Options.load(api))
            return false;

        static constexpr mods::KeyboardResponse s_Response{ mouseMotion, walkMultiplier, holdAim };
        return api.publishService(mods::KeyboardResponseService, &s_Response) && api.publishService(Service, &controls());
    }
}
