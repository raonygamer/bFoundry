#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/ModDiscovery.hpp>

#include <map>
#include <string>
#include <vector>

namespace blackout::mods
{
    class ModPreferences;

    struct LoadPlan
    {
        // Each after those it depends on.
        std::vector<const InstalledMod*> Order;
        // Why each mod chosen but left out cannot load, by UUID.
        std::map<std::string, std::string> Problems;
    };

    class BLACKOUT_API LoadOrder
    {
    public:
        // The mods to load: those the user turned on, by default those whose manifest says
        // so, those always active, and what they need. A mod whose dependencies are missing,
        // in versions it does not accept, built for another mod ABI or in a cycle is left
        // out, with those that need it.
        static LoadPlan plan(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences);

        // Whether mod is in plan's order.
        static bool loads(const LoadPlan& plan, const std::string& uuid);
    };
}
