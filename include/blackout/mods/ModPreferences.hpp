#pragma once

#include <blackout/Export.hpp>

#include <filesystem>
#include <map>
#include <string>

namespace blackout::mods
{
    // What the user chose of the mods, in the mods folder's enabled.json: "enabled", by
    // UUID, whether each is on, and "versions", by UUID, the version to load where several
    // are installed.
    class BLACKOUT_API ModPreferences
    {
    public:
        // Reads the mods folder's choices; none where it has no enabled.json, and none,
        // logged, where it cannot be read.
        static ModPreferences load(const std::filesystem::path& mods);

        // Whether the mod with uuid is on, or byDefault where the user did not say.
        bool enabled(const std::string& uuid, bool byDefault) const;

        // The version the user pinned the mod with uuid to, or none.
        const std::string* pinnedVersion(const std::string& uuid) const;

    private:
        std::map<std::string, bool> m_Enabled;
        std::map<std::string, std::string> m_Versions;
    };
}
