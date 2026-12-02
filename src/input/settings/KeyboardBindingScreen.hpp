#pragma once
#include <blackout/KeyboardBindings.hpp>
#include <blackout/OptionRowCommands.hpp>
#include <blackout/OptionScreen.hpp>
#include <blackout/Preferences.hpp>

namespace input
{
    class KeyboardBindingScreen
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        enum class Capture
        {
            Idle,
            Release,
            Listen,
            Finish
        };
        static KeyboardBindingScreen s_Instance;
        static blackout::OptionRow row(std::size_t index);
        static bool activate(std::size_t index, blackout::OptionAction action);
        static blackout::RowCommandResult poll(std::size_t index, bool back);
        static std::string label(std::size_t index);
        static const char* icon(std::size_t index);
        const blackout::KeyboardHardware* m_Hardware{};
        const blackout::PreferenceFile* m_File{};
        std::size_t m_Action{};
        Capture m_Capture{};
        bool m_DeleteHeld{};
    };
}
