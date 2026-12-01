blackout_add_package(blackout-input
    src/Mod.cpp
    src/keyboard/KeyboardMapping.cpp
    src/settings/SettingsMenu.cpp
    src/settings/InputMenus.cpp
    src/settings/GamepadBindingScreen.cpp
    src/settings/KeyboardBindingScreen.cpp
    src/motion/GyroSettings.cpp
    src/motion/MotionTracker.cpp
    src/settings/InputValue.cpp
    src/settings/ControllerSettings.cpp
    src/settings/KeyboardSettings.cpp
    src/controls/Bindings.cpp
    src/controls/MovieInput.cpp
    src/dualsense/AdaptiveTriggers.cpp
    src/dualsense/TriggerGate.cpp
    src/dualsense/TriggerMotor.cpp
    src/dualsense/TriggerSettings.cpp
    src/dualsense/WeaponAim.cpp
    src/dualsense/DualSense.cpp
    FILES assets/translations/menu.json
)
target_include_directories(blackout-input-module PRIVATE "${BLACKOUT_PACKAGES_DIR}/blackout-i18n/include" "${BLACKOUT_PACKAGES_DIR}/blackout-ui/include")
