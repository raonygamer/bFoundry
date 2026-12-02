#pragma once
#include "InputPreferences.hpp"
#include <blackout/SettingValues.hpp>

namespace input
{
    class KeyboardSettings
    {
    public:
        enum class Control : std::size_t
        {
            Horizontal,
            Vertical,
            AimHorizontal,
            AimVertical,
            InvertX,
            InvertY,
            HoldAim,
            WalkSpeed,
            Count
        };
        static constexpr char Service[] = "input.keyboard.settings.1";
        static const blackout::SettingValues& controls();
        static float walkMultiplier();
        static void mouseMotion(float& x, float& y, bool aiming);
        static bool holdAim();
        static bool publish(const blackout::ModAPI& api);

    private:
        static InputPreferences<Control> s_Options;
    };
}
