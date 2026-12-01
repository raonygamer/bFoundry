blackout_add_package(blackout-display
    src/Mod.cpp
    src/camera/CameraLens.cpp
    src/settings/DisplayMenu.cpp
    src/settings/DisplaySettings.cpp
    src/settings/MonitorList.cpp
    FILES assets/translations/menu.json
)
target_include_directories(blackout-display-module PRIVATE "${BLACKOUT_PACKAGES_DIR}/blackout-i18n/include" "${BLACKOUT_PACKAGES_DIR}/blackout-ui/include")
