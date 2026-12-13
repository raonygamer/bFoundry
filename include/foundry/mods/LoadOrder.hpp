#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/ModDiscovery.hpp>

#include <map>
#include <string>
#include <vector>

namespace foundry::mods
{
    class ModPreferences;

    /// The mods to load in a run, in order, and why those chosen but left out cannot load.
    struct LoadPlan
    {
        /// The mods to load, each after those it depends on; they point into the installed
        /// mods the plan was made from.
        std::vector<const InstalledMod*> Order;
        /// Why each mod chosen but left out cannot load, by UUID.
        std::map<std::string, std::string> Problems;
    };

    /// Chooses which installed mods load, and in what order.
    class FOUNDRY_API LoadOrder
    {
    public:
        /// The mods to load: those the user turned on, by default those whose manifest says
        /// so, those always active, and what they need.
        ///
        /// A mod whose dependencies are missing, in versions it does not accept, built for
        /// another mod ABI or in a cycle is left out, with those that need it, and its reason
        /// goes in the plan's problems.
        ///
        /// @param installed The installed mods, by UUID; the plan points into them, so they
        ///        outlive it.
        /// @param runtime The runtime's own manifest, which mods may depend on by its ID or
        ///        UUID.
        /// @param preferences What the user turned on and off.
        /// @return The order to load the mods in, and the problems of those left out.
        static LoadPlan Plan(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences);

        /// Whether a mod is in a plan's order.
        ///
        /// @param plan The plan to look in.
        /// @param uuid The mod's UUID.
        /// @return True where @p plan loads the mod.
        static bool Loads(const LoadPlan& plan, const std::string& uuid);
    };
}
