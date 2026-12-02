#pragma once
#include "ui/flash/MovieScript.hpp"
#include <blackout/MenuPage.hpp>
#include <blackout/TextInput.hpp>

namespace input
{
    class ProfileKeyboard
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void update(const blackout::EventInfo& event);
        static void stop();

    private:
        static ProfileKeyboard s_Instance;
        const blackout::TextInput* m_Input{};
        ui::MovieScript m_Script;
        void type(const blackout::MenuScript& page);
    };
}
