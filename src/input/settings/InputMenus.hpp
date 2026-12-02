#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/Preferences.hpp>

namespace input
{
    class InputMenus
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static void resetKeyboard();
        static void resetController();
        static const blackout::PreferenceFile* s_File;
    };
}
