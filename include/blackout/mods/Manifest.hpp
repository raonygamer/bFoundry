#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/ModVersion.hpp>
#include <blackout/mods/VersionRange.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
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

    // A mod's mod.json. Its properties are snake_case; "os" lists the systems the package
    // has a library for, and a manifest without it is one made for Windows, as all were
    // before the list.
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
        std::vector<std::string> Systems;
        std::vector<Dependency> Dependencies;
        // A runtime's: the UUIDs of mods it took the place of, which are not loaded.
        std::vector<std::string> Supersedes;
        bool IsRuntime = false;
        // Loaded whatever the user chose, as what other mods need.
        bool AlwaysActive = false;
        // Loaded unless the user turned it off.
        bool DefaultEnabled = false;

        // Reads the manifest at path, or says what is wrong with it.
        static std::expected<Manifest, std::string> read(const std::filesystem::path& path);

        // Whether "os" names this system.
        bool runsHere() const;
    };
}
