#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/ModDiscovery.hpp>

#include <map>
#include <string>
#include <vector>

namespace blackout::mods
{
    class ModPreferences;

    class BLACKOUT_API LoadOrder
    {
    public:
        // The mods to load, each after those it depends on: those the user turned on, by
        // default those whose manifest says so, those always active, and what they need.
        // A mod whose dependencies are missing, in versions it does not accept, built for
        // another mod ABI or in a cycle is left out, logged, with those that need it.
        static std::vector<const InstalledMod*> plan(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences);
    };
}
