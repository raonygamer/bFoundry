#pragma once
#include <blackout/ModAPI.hpp>

bool RegisterButtonPrompts(const blackout::ModAPI*, const char*);
bool RegisterControlHUD(const blackout::ModAPI*, const char*);
bool RegisterFrontend(const blackout::ModAPI*, const char*);
bool RegisterFocusAudio(const blackout::ModAPI*, const char*);
bool RegisterSubtitles(const blackout::ModAPI*, const char*);
bool RegisterCaptionRenderer(const blackout::ModAPI* api);
