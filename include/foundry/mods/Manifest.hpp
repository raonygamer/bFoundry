#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>
#include <foundry/Version.hpp>

#include <foundry/mods/ModVersion.hpp>
#include <foundry/mods/VersionRange.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace foundry::mods
{
    /// Another mod a mod needs, by its "id" or "uuid", in the versions it accepts. An optional one need not be
    /// installed, but must be in those versions where it is.
    struct Dependency
    {
        std::string Reference; ///< Named ID or normalized UUID of the required package.
        VersionRange Versions; ///< Releases satisfying this dependency.
        bool Optional = false; ///< Permits absence while retaining the version constraint if present.
    };

    /// Game phase in which an enabled mod should run.
    enum class ModActivation : std::uint8_t
    {
        Always,   ///< Run independently of the game's phase.
        Gameplay, ///< Start on entering gameplay and stop on leaving it.
        FrontEnd  ///< Start outside gameplay and stop on entering a mission.
    };

    /// A mod's mod.json, which its build makes from its mod.json.in. Its properties are snake_case; "executables"
    /// names the package's library for each system it is built for, by the system's name: "linux" or "windows".
    struct FOUNDRY_API Manifest
    {
        /// Lowercase letters, digits and single hyphens starting with a letter, empty for legacy UUID-only
        /// manifests.
        std::string ID;
        std::string Namespace; ///< Required snake_case prefix of identifiers owned by this package.
        /// Normalized lowercase identity shared by all package versions.
        std::string UUID;
        std::string Name;        ///< Display label in the MODS list.
        std::string Author;      ///< Creator credit from the package.
        std::string Description; ///< Summary shown to the player.
        std::string VersionText; ///< Exact version spelling used for display and installation paths.
        ModVersion Version;      ///< Parsed version for ordering and dependency checks.
        /// The mod ABI it is built for: ModABIVersion for the mods the runtime loads.
        foundry::Version APIVersion;
        /// The library's file in the package, by system.
        std::map<std::string, std::string> Executables;
        std::vector<Dependency> Dependencies; ///< Version constraints on the runtime and other mods.
        /// A runtime's: the UUIDs of mods it took the place of, which are not loaded.
        std::vector<std::string> Supersedes;
        bool IsRuntime = false; ///< Marks the runtime loaded by bRunner itself.
        /// Loaded whatever the user chose, as what other mods need.
        bool AlwaysActive = false;
        /// Loaded unless the user turned it off.
        bool DefaultEnabled = false;
        /// Started and stopped as the user turns it on and off while the game runs, its library closed once
        /// stopped: see ModModule::Stop.
        bool Reloadable = false;
        /// "activation": "always", "gameplay" or "frontend"; other than always only for a reloadable mod, which
        /// can start and stop as the game changes.
        ModActivation Activation = ModActivation::Always;

        /// Checks a schema version 1 manifest, including identities, versions and package filenames.
        ///
        /// @param path Path to the package's mod.json.
        /// @return Validated metadata or the reason reading or validation failed.
        static std::expected<Manifest, std::string> Read(const runner::package::Path& path);

        /// Reads the optional "declared_dependencies" labels for the MODS browser.
        ///
        /// @param path Path to the package's mod.json.
        /// @return Display names in manifest order. These never participate in load order or version checks.
        static std::vector<std::string> ReadDeclaredDependencies(const runner::package::Path& path);

        /// Looks up the current host in the executable map.
        ///
        /// @return Package-local filename or no value without a build for this system.
        std::optional<std::string> GetExecutable() const;
    };
}
