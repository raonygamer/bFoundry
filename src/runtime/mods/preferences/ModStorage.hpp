#pragma once
#include <blackout/JSONPreferences.hpp>
#include <blackout/ModData.hpp>
#include <filesystem>

namespace mods
{
    class ModStorage
    {
    public:
        static std::filesystem::path directory(const blackout::ModAPI& owner);
        static const blackout::ModData& directories();
        static const blackout::JSONPreferences& service();
    };
}
