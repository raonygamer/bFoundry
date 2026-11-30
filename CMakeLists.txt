blackout_add_package(blackout-interface
    src/Mod.cpp
    src/prompts/ButtonPrompts.cpp
    src/hud/ControlHUD.cpp
    src/frontend/Frontend.cpp
    src/focusaudio/FocusAudio.cpp
    src/subtitles/CaptionRenderer.cpp
    src/subtitles/SubtitleLibrary.cpp
    src/subtitles/SubtitlePlayback.cpp
    ASSETS subtitles.en_US.json
)
target_include_directories(blackout-interface-module PRIVATE "${tomlplusplus_SOURCE_DIR}/vendor")
