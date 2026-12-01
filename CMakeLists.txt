blackout_add_package(blackout-interface
    src/Mod.cpp
    src/settings/SettingsMenu.cpp
    src/menu/TitleMenu.cpp
    src/prompts/ButtonPrompts.cpp
    src/hud/ControlHUD.cpp
    src/frontend/MenuRails.cpp
    src/frontend/Frontend.cpp
    src/focusaudio/FocusAudio.cpp
    src/settings/InterfaceSettings.cpp
    src/frontend/ColourFilter.cpp
    src/frontend/MenuOverlay.cpp
    src/subtitles/CaptionRenderer.cpp
    src/subtitles/SubtitleLibrary.cpp
    src/subtitles/SubtitlePlayback.cpp
    ASSETS subtitles.en_US.json
    FILES assets/translations/menu.json
)
target_include_directories(blackout-interface-module PRIVATE "${tomlplusplus_SOURCE_DIR}/vendor" "${BLACKOUT_PACKAGES_DIR}/blackout-ui/include" "${BLACKOUT_PACKAGES_DIR}/blackout-i18n/include")
