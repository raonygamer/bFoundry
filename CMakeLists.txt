blackout_add_package(blackout-audio
    src/Mod.cpp
    src/settings/SettingsMenu.cpp
    src/settings/AudioSettings.cpp
    FILES assets/translations/menu.json
)
target_include_directories(blackout-audio-module PRIVATE "${BLACKOUT_PACKAGES_DIR}/blackout-ui/include" "${BLACKOUT_PACKAGES_DIR}/blackout-i18n/include")
