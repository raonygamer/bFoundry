#pragma once
#include <blackout/JSONPreferences.hpp>
#include <blackout/ModData.hpp>

namespace mods
{
    class ModStorage
    {
    public:
        static const blackout::ModData& directories();
        static const blackout::JSONPreferences& service();
    };
}
