#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <foundry/mods/Manifest.hpp>

#include <filesystem>
#include <map>
#include <string>

namespace foundry::mods
{
    /// A mod installed in the mods folder, with its library for this system.
    struct InstalledMod
    {
        Manifest Info;                   ///< Validated package metadata.
        runner::package::Path Directory; ///< Root containing mod.json and the shared library.
        runner::package::Path Library;   ///< Host executable resolved within the package root.
        /// In the mods folder's bundled folder, where bRunner's own mods are.
        bool Bundled = false;
    };

    /// Selects one installed package per UUID from the user and bundled folders.
    class FOUNDRY_API ModDiscovery
    {
    public:
        /// Prefers the newest version and user installations on ties. Skips runtimes,
        /// superseded packages and missing host builds, logging broken packages and conflicting identities.
        ///
        /// @param mods Folder containing user packages and the bundled subfolder.
        /// @param runtime Runtime identifying itself and the packages it supersedes.
        /// @return Eligible installations by UUID, including disabled mods.
        static std::map<std::string, InstalledMod> Find(const std::filesystem::path& mods, const Manifest& runtime);

        /// Scans for ordinary mods and tracks runtime updates waiting for a restart.
        ///
        /// @param mods Package root including bundled copies.
        /// @param runtime Active runtime whose identity and exclusions apply to the running session.
        /// @param latest If supplied, receives the newest matching host runtime, including the active one.
        /// @return The same catalog as the two-argument overload. The runtime is never started as a child mod.
        static std::map<std::string, InstalledMod> Find(const std::filesystem::path& mods, const Manifest& runtime, Manifest* latest);
    };
}
