#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/Manifest.hpp>

#include <filesystem>
#include <map>
#include <string>

namespace foundry::mods
{
    class ModPreferences;

    /// A mod installed in the mods folder, with its library for this system.
    struct InstalledMod
    {
        Manifest Info;                   ///< Validated package metadata.
        std::filesystem::path Directory; ///< Root containing mod.json and the shared library.
        std::filesystem::path Library;   ///< Host executable resolved within the package root.
        /// In the mods folder's bundled folder, where bRunner's own mods are.
        bool Bundled = false;
    };

    /// Selects one installed package per UUID from the user and bundled folders.
    class FOUNDRY_API ModDiscovery
    {
    public:
        /// Prefers pinned versions, then newer versions and user installations on ties. Skips runtimes,
        /// superseded packages and missing host builds, logging broken packages and conflicting identities.
        ///
        /// @param mods Folder containing user packages and the bundled subfolder.
        /// @param runtime Runtime identifying itself and the packages it supersedes.
        /// @param preferences User's exact version pins.
        /// @return Eligible installations by UUID, including disabled mods.
        static std::map<std::string, InstalledMod> Find(const std::filesystem::path& mods, const Manifest& runtime, const ModPreferences& preferences);
    };
}
