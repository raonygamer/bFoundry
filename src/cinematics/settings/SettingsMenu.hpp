#pragma once
#include <atomic>
#include <blackout/ModAPI.hpp>
#include <blackout/Preferences.hpp>

namespace cinematics
{
    class SettingsMenu
    {
    public:
        static bool publish(const blackout::ModAPI& api);

        static bool skip(const char* name, std::size_t length);

    private:
        enum class Control
        {
            FMVScale,
            SkipIntros
        };
        static float frameScale(float nativeWidth, float& verticalScale);
        static void value(int control, int step, char* text, std::size_t size);
        static void reset();
        static const blackout::Preferences* s_Preferences;
        static std::atomic<bool> s_SkipIntros;
        static std::atomic<bool> s_FillFrame;
    };
}
