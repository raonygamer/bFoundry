#pragma once

#include <foundry/Export.hpp>

#include <filesystem>
#include <map>
#include <string>

namespace foundry::mods
{
    /// What the user chose of the mods, in the mods folder's enabled.json: "enabled", by UUID, whether each is
    /// on, and "versions", by UUID, the version to load where several are installed.
    class FOUNDRY_API ModPreferences
    {
    public:
        /// Reads enabled.json and ignores entries of the wrong type.
        ///
        /// @param mods Root folder containing enabled.json.
        /// @return Choices or empty defaults if unavailable, with malformed documents logged.
        static ModPreferences Load(const std::filesystem::path& mods);

        /// Resolves the explicit choice before the manifest default.
        ///
        /// @param uuid Mod UUID, lowercase for lookup.
        /// @param byDefault Manifest default used without an explicit choice.
        /// @return User preference or @p byDefault when unset.
        bool IsEnabled(const std::string& uuid, bool byDefault) const;

        /// Looks up an explicit version selection.
        ///
        /// @param uuid Mod UUID, lowercase for lookup.
        /// @return Borrowed version string or null without a pin.
        const std::string* PinnedVersion(const std::string& uuid) const;

        /// Records the choice in memory using a lowercase UUID.
        ///
        /// @param uuid Mod UUID, lowercase for lookup.
        /// @param on Whether to enable the package.
        void SetEnabled(const std::string& uuid, bool on);
        /// Chooses an installed version for subsequent discovery.
        ///
        /// @param uuid Mod UUID, lowercase for lookup.
        /// @param version Exact version string from mod.json.
        void Pin(const std::string& uuid, std::string version);

        /// Exposes the requested version selections.
        ///
        /// @return Map owned by these preferences.
        const std::map<std::string, std::string>& GetPins() const noexcept
        {
            return versions;
        }

        /// Replaces enabled.json through a temporary file.
        ///
        /// @param mods Root folder containing enabled.json.
        /// @return False on write or rename failure, with a diagnostic logged.
        bool Save(const std::filesystem::path& mods) const;

        /// Compares both activation choices and pinned versions.
        ///
        /// @return True if both preference sets contain identical entries.
        bool operator==(const ModPreferences&) const = default;

    private:
        std::map<std::string, bool> enabled;         ///< Explicit on or off choices by lowercase UUID.
        std::map<std::string, std::string> versions; ///< Exact version spellings keyed by lowercase UUID.
    };
}
