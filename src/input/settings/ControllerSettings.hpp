#pragma once
#include "InputPreferences.hpp"
#include <blackout/SettingValues.hpp>

namespace input
{
    class ControllerSettings
    {
    public:
        enum class Control : std::size_t
        {
            Horizontal,
            Vertical,
            AimHorizontal,
            AimVertical,
            InvertX,
            HoldAim,
            AimAssist,
            DeadZone,
            Rumble,
            Count
        };
        static constexpr char Service[] = "input.controller.settings.1";
        static const blackout::SettingValues& controls();
        static void look(float& x, float& y, bool aiming);
        static bool holdAim();
        static bool aimAssist();
        static bool publish(const blackout::ModAPI& api);

    private:
        static InputPreferences<Control> s_Options;
    };
}
