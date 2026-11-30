#include "Features.hpp"
#include <blackout/ModAPI.hpp>
#include "mods/services/Providers.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
namespace {
bool ShouldMute(bool enabled, void* window) {
    auto hwnd = static_cast<HWND>(window);
    return enabled && hwnd && IsWindowVisible(hwnd) && (IsIconic(hwnd) || GetForegroundWindow() != hwnd);
}
constexpr mods::FocusAudio s_Focus{ShouldMute};
}
bool RegisterFocusAudio(const blackout::ModAPI* api, const char*) {
    return api->PublishService(api->Owner, "audio.background.1", &s_Focus);
}
