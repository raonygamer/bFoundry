#pragma once

#include <foundry/Export.hpp>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace foundry
{
    /// Keeps the runtime's JSON document in memory, with one object per feature. Reads repair missing or invalid
    /// settings, so the next save includes their defaults.
    ///
    /// @note Read during startup. The options menu changes values and saves them on the title thread as pages
    ///       close. Access must be serialized.
    class FOUNDRY_API Settings
    {
    public:
        /// Starts with empty settings if the file cannot be read. Logs a warning if its contents are not a JSON
        /// object.
        ///
        /// @param settingsPath File to read and later replace. An empty path or a path without a filename keeps settings in memory.
        explicit Settings(std::filesystem::path settingsPath);

        /// Reads a switch, storing its default where needed.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param fallback Default to store if the entry needs repair.
        /// @return The stored boolean or @p fallback for a missing or non-boolean value.
        bool Flag(std::string_view feature, std::string_view name, bool fallback);
        /// Reads an integer within inclusive limits.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param fallback Default to store if the entry needs repair.
        /// @param minimum Smallest accepted integer.
        /// @param maximum Largest accepted integer, at least @p minimum.
        /// @return The stored integer, or @p fallback clamped to the interval for an absent, invalid or
        ///         out-of-range entry.
        std::int64_t Integer(std::string_view feature, std::string_view name, std::int64_t fallback, std::int64_t minimum, std::int64_t maximum);
        /// Accepts both integer and floating-point JSON values.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param fallback Default to store if the entry needs repair.
        /// @return The number or @p fallback for a missing or nonnumeric entry.
        double Real(std::string_view feature, std::string_view name, double fallback);
        /// Reads a string and repairs an absent or invalid entry.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param fallback Default to store if the entry needs repair.
        /// @return A copy of the text or @p fallback.
        std::string Text(std::string_view feature, std::string_view name, std::string_view fallback);

        /// Queues a changed switch for the next save.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param setting New value to keep in memory.
        void SetFlag(std::string_view feature, std::string_view name, bool setting);
        /// Queues an integer without applying the read-time range check.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param setting New value to keep in memory.
        void SetInteger(std::string_view feature, std::string_view name, std::int64_t setting);
        /// Queues a numeric change for the next save.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param setting New value to keep in memory.
        void SetReal(std::string_view feature, std::string_view name, double setting);
        /// Copies the text into the settings for the next save.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @param setting New value to keep in memory.
        void SetText(std::string_view feature, std::string_view name, std::string_view setting);

        /// Writes changes through a temporary file renamed over the old one. Logs write and rename failures and
        /// retains pending changes for retry. In-memory settings never touch the filesystem.
        void Save();

    private:
        /// Ensures that the feature has an object and the setting has an entry.
        ///
        /// @param feature Top-level section key.
        /// @param name Setting key within the section.
        /// @return A mutable slot in the document, initially null for a new setting.
        nlohmann::json& Value(std::string_view feature, std::string_view name);

        std::filesystem::path file; ///< Destination in the runtime's data directory.
        /// Document shared by all features, including unrecognized entries.
        nlohmann::json values = nlohmann::json::object();
        bool changed = false; ///< Whether a repair or edit awaits a successful save.
    };
}
