blackout_add_package(blackout-interface
    src/Mod.cpp
    src/prompts/ButtonPrompts.cpp
    src/hud/ControlHUD.cpp
    src/frontend/Frontend.cpp
    src/focusaudio/FocusAudio.cpp
    src/subtitles/CaptionRenderer.cpp
    src/subtitles/Subtitles.cpp
)
target_include_directories(blackout-interface PRIVATE "${tomlplusplus_SOURCE_DIR}/vendor")
configure_file(assets/black-subtitles-v1.json "${CMAKE_BINARY_DIR}/mods/blackout-interface/black-subtitles-v1.json" COPYONLY)
install(FILES assets/black-subtitles-v1.json DESTINATION mods/blackout-interface COMPONENT BlackoutPackages)
