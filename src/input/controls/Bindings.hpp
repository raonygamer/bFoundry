#pragma once
#include <blackout/GamepadBindings.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PreferenceStrings.hpp>
#include <blackout/Preferences.hpp>
#include <mutex>

namespace input
{
    class Bindings
    {
    public:
        static void reset();
        static bool publish(const blackout::ModAPI& api);
        static blackout::GamepadLayout layout();
        static blackout::ButtonPrompt prompt(int action);
        static void capture(blackout::GamepadCapture& state, int action);

    private:
        static Bindings s_Instance;
        std::mutex m_Mutex;
        blackout::GamepadLayout m_Layout;
        const blackout::GamepadHardware* m_Hardware{};
        const blackout::PreferenceStrings* m_Strings{};
        const blackout::PreferenceFile* m_File{};
        static void remap(const blackout::GamepadLayout& layout, std::uint8_t* analog, std::uint16_t& buttons);
    };
}
