#pragma once
#include <blackout/I18N.hpp>

namespace localization
{
    class GameLanguage
    {
    public:
        static bool publish(const blackout::ModAPI& api, blackout::LocalizationOwner owner);
        static bool pending();
    };
}
