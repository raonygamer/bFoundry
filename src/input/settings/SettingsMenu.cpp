#include "SettingsMenu.hpp"
#include "../dualsense/TriggerSettings.hpp"
#include "../motion/GyroSettings.hpp"
#include "ControllerSettings.hpp"
#include "GamepadBindingScreen.hpp"
#include "KeyboardBindingScreen.hpp"
#include "KeyboardSettings.hpp"
#include <blackout/ValueScreen.hpp>

namespace input
{
    bool SettingsMenu::publish(const blackout::ModAPI& api)
    {
        if (!KeyboardSettings::publish(api) || !ControllerSettings::publish(api) || !GyroSettings::publish(api) || !TriggerSettings::publish(api))
            return false;
        static constexpr blackout::MenuItem s_Mouse[]{
            { 1, 0, 1, "MOUSE", "blackout-input/horizontal_sensitivity", blackout::ControlKind::Value, KeyboardSettings::Control::Horizontal, KeyboardSettings::Service },
            { 1, 0, 2, "MOUSE", "blackout-input/vertical_sensitivity", blackout::ControlKind::Value, KeyboardSettings::Control::Vertical, KeyboardSettings::Service },
            { 1, 0, 3, "MOUSE", "blackout-input/aim_horizontal_sensitivity", blackout::ControlKind::Value, KeyboardSettings::Control::AimHorizontal, KeyboardSettings::Service },
            { 1, 0, 4, "MOUSE", "blackout-input/aim_vertical_sensitivity", blackout::ControlKind::Value, KeyboardSettings::Control::AimVertical, KeyboardSettings::Service },
            { 1, 0, 5, "MOUSE", "blackout-input/invert_x_axis", blackout::ControlKind::Value, KeyboardSettings::Control::InvertX, KeyboardSettings::Service },
            { 1, 0, 6, "MOUSE", "blackout-input/invert_y_axis", blackout::ControlKind::Value, KeyboardSettings::Control::InvertY, KeyboardSettings::Service },
            { 1, 0, 7, "MOUSE", "blackout-input/hold_to_aim", blackout::ControlKind::Value, KeyboardSettings::Control::HoldAim, KeyboardSettings::Service },
        };
        static constexpr blackout::MenuItem s_Controller[]{
            { 2, 0, 1, "GENERAL", "blackout-input/horizontal_sensitivity", blackout::ControlKind::Value, ControllerSettings::Control::Horizontal, ControllerSettings::Service },
            { 2, 0, 2, "GENERAL", "blackout-input/vertical_sensitivity", blackout::ControlKind::Value, ControllerSettings::Control::Vertical, ControllerSettings::Service },
            { 2, 0, 3, "GENERAL", "blackout-input/aim_horizontal_sensitivity", blackout::ControlKind::Value, ControllerSettings::Control::AimHorizontal, ControllerSettings::Service },
            { 2, 0, 4, "GENERAL", "blackout-input/aim_vertical_sensitivity", blackout::ControlKind::Value, ControllerSettings::Control::AimVertical, ControllerSettings::Service },
            { 2, 0, 5, "GENERAL", "blackout-input/invert_x_axis", blackout::ControlKind::Value, ControllerSettings::Control::InvertX, ControllerSettings::Service },
            { 2, 0, 6, "GENERAL", "blackout-input/hold_to_aim", blackout::ControlKind::Value, ControllerSettings::Control::HoldAim, ControllerSettings::Service },
            { 2, 0, 7, "GENERAL", "blackout-input/aim_assist", blackout::ControlKind::Value, ControllerSettings::Control::AimAssist, ControllerSettings::Service },
            { 2, 0, 8, "GENERAL", "blackout-input/deadzone", blackout::ControlKind::Value, ControllerSettings::Control::DeadZone, ControllerSettings::Service },
            { 2, 0, 9, "GENERAL", "blackout-input/rumble_intensity", blackout::ControlKind::Value, ControllerSettings::Control::Rumble, ControllerSettings::Service },
        };
        static constexpr blackout::MenuItem s_Gyro[]{
            { 2, 3, 40, "GYRO", "blackout-input/gyro_aiming", blackout::ControlKind::Value, GyroSettings::Control::Enabled, GyroSettings::Service },
            { 2, 3, 41, "GYRO", "blackout-input/gyro_sensitivity", blackout::ControlKind::Value, GyroSettings::Control::Sensitivity, GyroSettings::Service },
            { 2, 3, 42, "GYRO", "blackout-input/gyro_axis", blackout::ControlKind::Value, GyroSettings::Control::Axis, GyroSettings::Service },
            { 2, 3, 43, "GYRO", "blackout-input/gyro_button", blackout::ControlKind::Value, GyroSettings::Control::Button, GyroSettings::Service },
            { 2, 3, 44, "GYRO", "blackout-input/gyro_button_mode", blackout::ControlKind::Value, GyroSettings::Control::Mode, GyroSettings::Service },
            { 2, 3, 45, "GYRO", "blackout-input/recenter_button", blackout::ControlKind::Value, GyroSettings::Control::Recenter, GyroSettings::Service },
            { 2, 3, 46, "GYRO", "blackout-input/calibrate_gyro", blackout::ControlKind::Value, GyroSettings::Control::Calibrate, GyroSettings::Service },
            { 2, 3, 47, "GYRO", "blackout-input/gyro_activation", blackout::ControlKind::Value, GyroSettings::Control::Activation, GyroSettings::Service },
            { 2, 3, 48, "GYRO", "blackout-input/gyro_aim_gain", blackout::ControlKind::Value, GyroSettings::Control::Precision, GyroSettings::Service },
            { 2, 3, 49, "GYRO", "blackout-input/gyro_invert_pitch", blackout::ControlKind::Value, GyroSettings::Control::InvertPitch, GyroSettings::Service },
            { 2, 3, 50, "GYRO", "blackout-input/gyro_invert_yaw", blackout::ControlKind::Value, GyroSettings::Control::InvertYaw, GyroSettings::Service },
            { 2, 3, 51, "GYRO", "blackout-input/gyro_invert_roll", blackout::ControlKind::Value, GyroSettings::Control::InvertRoll, GyroSettings::Service },
            { 2, 3, 52, "GYRO", "blackout-input/gyro_dead_zone", blackout::ControlKind::Value, GyroSettings::Control::DeadZone, GyroSettings::Service },
        };
        static constexpr blackout::MenuItem s_Triggers[]{
            { 2, 1, 11, "ADAPTIVE TRIGGERS", "blackout-input/enable_trigger_effects", blackout::ControlKind::Value, TriggerSettings::Control::Enabled, TriggerSettings::Service },
            { 2, 1, 12, "ADAPTIVE TRIGGERS", "blackout-input/weapon", blackout::ControlKind::Value, TriggerSettings::Control::Weapon, TriggerSettings::Service },
            { 2, 1, 13, "ADAPTIVE TRIGGERS", "blackout-input/aim_trigger_mode", blackout::ControlKind::Value, TriggerSettings::Control::AimMode, TriggerSettings::Service },
            { 2, 1, 14, "ADAPTIVE TRIGGERS", "blackout-input/aim_activation_point", blackout::ControlKind::Value, TriggerSettings::Control::AimPoint, TriggerSettings::Service },
            { 2, 1, 15, "ADAPTIVE TRIGGERS", "blackout-input/aim_resistance", blackout::ControlKind::Value, TriggerSettings::Control::Aim, TriggerSettings::Service },
            { 2, 1, 16, "ADAPTIVE TRIGGERS", "blackout-input/fire_trigger_mode", blackout::ControlKind::Value, TriggerSettings::Control::FireMode, TriggerSettings::Service },
            { 2, 1, 17, "ADAPTIVE TRIGGERS", "blackout-input/fire_activation_point", blackout::ControlKind::Value, TriggerSettings::Control::FirePoint, TriggerSettings::Service },
            { 2, 1, 18, "ADAPTIVE TRIGGERS", "blackout-input/wait_for_trigger_resistance", blackout::ControlKind::Value, TriggerSettings::Control::FollowResistance, TriggerSettings::Service },
            { 2, 1, 19, "ADAPTIVE TRIGGERS", "blackout-input/fire_resistance", blackout::ControlKind::Value, TriggerSettings::Control::Fire, TriggerSettings::Service },
            { 2, 1, 20, "ADAPTIVE TRIGGERS", "blackout-input/recoil_strength", blackout::ControlKind::Value, TriggerSettings::Control::Recoil, TriggerSettings::Service },
            { 2, 1, 21, "ADAPTIVE TRIGGERS", "blackout-input/pulse_of_shot_interval", blackout::ControlKind::Value, TriggerSettings::Control::Duration, TriggerSettings::Service },
            { 2, 1, 22, "ADAPTIVE TRIGGERS", "blackout-input/kick_across_fire_point", blackout::ControlKind::Value, TriggerSettings::Control::CrossBreak, TriggerSettings::Service },
        };

        return GamepadBindingScreen::publish(api) && blackout::ValueScreen<s_Triggers>::publish(api, "input.screen.triggers.1", TriggerSettings::controls()) &&
               blackout::ValueScreen<s_Mouse>::publish(api, "input.screen.mouse.1", KeyboardSettings::controls()) &&
               blackout::ValueScreen<s_Controller>::publish(api, "input.screen.controller.1", ControllerSettings::controls()) &&
               blackout::ValueScreen<s_Gyro>::publish(api, "input.screen.gyro.1", GyroSettings::controls()) &&
               KeyboardBindingScreen::publish(api);
    }
}
