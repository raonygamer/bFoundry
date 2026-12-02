#pragma once
#include <blackout/JSONPreferences.hpp>

namespace mods
{
    class ModStorage
    {
    public:
        static const blackout::JSONPreferences& service();
    };
}
