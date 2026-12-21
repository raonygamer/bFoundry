#pragma once

#include <foundry/Export.hpp>

#include <filesystem>
#include <map>
#include <string>

namespace foundry::mods
{
    /// Explicit on or off choices by UUID in the mods folder's enabled.json.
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

        /// Records the choice in memory using a lowercase UUID.
        ///
        /// @param uuid Mod UUID, lowercase for lookup.
        /// @param on Whether to enable the package.
        void SetEnabled(const std::string& uuid, bool on);

        /// Replaces enabled.json through a temporary file.
        ///
        /// @param mods Root folder containing enabled.json.
        /// @return False on write or rename failure, with a diagnostic logged.
        bool Save(const std::filesystem::path& mods) const;

        /// Compares activation choices.
        ///
        /// @return True if both preference sets contain identical entries.
        bool operator==(const ModPreferences&) const = default;

    private:
        std::map<std::string, bool> enabled; ///< Explicit on or off choices by lowercase UUID.
    };
}
