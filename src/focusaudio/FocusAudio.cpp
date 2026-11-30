#include "FocusAudio.hpp"
#include <blackout/ModAPI.hpp>
#include "mods/services/Providers.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace presentation {
bool FocusAudio::shouldMute(bool enabled, void* window) {
    auto hwnd = static_cast<HWND>(window);
    return enabled && hwnd && IsWindowVisible(hwnd) && (IsIconic(hwnd) || GetForegroundWindow() != hwnd);
}

bool FocusAudio::publish(const blackout::ModAPI& api, const char*) {
    static constexpr mods::FocusAudio s_Focus{shouldMute};
    return api.publishService("audio.background.1", &s_Focus);
}
}
