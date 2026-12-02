#pragma once
#include <blackout/ModAPI.hpp>

namespace audio
{
    class SettingsMenu
    {
    public:
        static bool publish(const blackout::ModAPI& api);
    };
}
