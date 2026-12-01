#include "FocusAudio.hpp"
#include "mods/services/Providers.hpp"
#include "settings/InterfaceSettings.hpp"
#include <blackout/ModAPI.hpp>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace presentation
{
    bool FocusAudio::shouldMute(void* window)
    {
        auto hwnd = static_cast<HWND>(window);
        return InterfaceSettings::pauseOnFocusLoss() && hwnd && IsWindowVisible(hwnd) && (IsIconic(hwnd) || GetForegroundWindow() != hwnd);
    }

    bool FocusAudio::publish(const blackout::ModAPI& api, const char*)
    {
        static constexpr mods::FocusAudio s_Focus{ shouldMute };
        return api.publishService("window.background-pause.1", &s_Focus);
    }
}
