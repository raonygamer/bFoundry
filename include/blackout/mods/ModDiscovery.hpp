#pragma once

#include <blackout/Export.hpp>

#include <blackout/mods/Manifest.hpp>

#include <filesystem>
#include <map>
#include <string>

namespace blackout::mods
{
    class ModPreferences;

    // A mod installed in the mods folder, with its library for this system.
    struct InstalledMod
    {
        Manifest Info;
        std::filesystem::path Directory;
        std::filesystem::path Library;
        // In the mods folder's bundled folder, where bRunner's own mods are.
        bool Bundled = false;
    };

    class BLACKOUT_API ModDiscovery
    {
    public:
        // The mods in mods and its bundled folder that may load beside runtime, by UUID:
        // of each, the version the user pinned, else the newest, a copy the user installed
        // before a bundled one of the same version. Runtimes, the mods runtime supersedes
        // and those for other systems are left out; broken ones are logged.
        static std::map<std::string, InstalledMod> find(const std::filesystem::path& mods, const Manifest& runtime, const ModPreferences& preferences);
    };
}
