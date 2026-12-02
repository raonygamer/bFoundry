#pragma once
#include <array>
#include <atomic>
#include <blackout/ModAPI.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/SettingValues.hpp>
#include <mutex>

namespace presentation
{
    class InterfaceSettings
    {
    public:
        enum class Control
        {
            FPSCounter = 4,
            ColourBlind,
            MenuAnimations,
            PauseOnFocusLoss,
            AnimationSpeed = 9
        };
        static constexpr char Service[] = "interface.settings.1";
        static const blackout::SettingValues& controls();
        static bool publish(const blackout::ModAPI& api);
        static bool fpsCounter();
        static unsigned colourBlind();
        static bool menuAnimations();
        static unsigned animationSpeed();
        static bool pauseOnFocusLoss();

    private:
        static constexpr std::size_t s_Count = static_cast<size_t>(Control::AnimationSpeed) + 1;
        static std::array<std::atomic<int>, s_Count> s_Values;
        static const blackout::Preferences* s_Preferences;
        static std::mutex s_Mutex;
        static void load(bool defaults);
        static void value(int control, int step, char* text, std::size_t size);
    };
}
