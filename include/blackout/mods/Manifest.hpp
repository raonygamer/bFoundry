#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/ModVersion.hpp>
#include <blackout/mods/VersionRange.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace blackout::mods
{
    // Another mod a mod needs, by its "id" or "uuid", in the versions it accepts. An optional
    // one need not be installed, but must be in those versions where it is.
    struct Dependency
    {
        std::string Reference;
        VersionRange Versions;
        bool Optional = false;
    };

    // When a mod runs: always, or only in a level's gameplay or only in the front end, where
    // it starts as the game enters it and stops as it leaves.
    enum class ModActivation : std::uint8_t
    {
        Always,
        Gameplay,
        FrontEnd
    };

    // A mod's mod.json, which its build makes from its mod.json.in. Its properties are
    // snake_case; "executables" names the package's library for each system it is built for,
    // by the system's name: "linux" or "windows".
    struct BLACKOUT_API Manifest
    {
        // A lowercase name of letters, digits and single hyphens.
        std::string ID;
        // Lowercase.
        std::string UUID;
        std::string Name;
        std::string Author;
        std::string Description;
        std::string VersionText;
        ModVersion Version;
        // The mod ABI it is built for: ModABIVersion for the mods the runtime loads.
        std::uint32_t APIVersion = 0;
        // The library's file in the package, by system.
        std::map<std::string, std::string> Executables;
        std::vector<Dependency> Dependencies;
        // A runtime's: the UUIDs of mods it took the place of, which are not loaded.
        std::vector<std::string> Supersedes;
        bool IsRuntime = false;
        // Loaded whatever the user chose, as what other mods need.
        bool AlwaysActive = false;
        // Loaded unless the user turned it off.
        bool DefaultEnabled = false;
        // Started and stopped as the user turns it on and off while the game runs, its
        // library closed once stopped: see ModModule::Stop.
        bool Reloadable = false;
        // "activation": "always", "gameplay" or "frontend"; other than always only for a
        // reloadable mod, which can start and stop as the game changes.
        ModActivation Activation = ModActivation::Always;

        // Reads the manifest at path, or says what is wrong with it.
        static std::expected<Manifest, std::string> read(const std::filesystem::path& path);

        // The package's library for this system, or none where it is not built for it.
        std::optional<std::string> executable() const;
    };
}
