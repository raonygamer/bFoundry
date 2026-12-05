#pragma once

#include <blackout/Export.hpp>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace blackout
{
    // The runtime's settings, kept in a JSON file in its data folder: an object for each
    // feature, holding its values by name. A value that is missing or out of range reads as
    // its default, and save writes every value read, so that the file lists what may be set.
    // Read as the runtime starts, before the title runs; the options menu changes values
    // and saves them as its pages close, on the title's thread. Not thread-safe.
    class BLACKOUT_API Settings
    {
    public:
        // Reads file; a missing or unreadable file reads as empty, and is logged if unreadable.
        explicit Settings(std::filesystem::path file);

        bool flag(std::string_view feature, std::string_view name, bool fallback);
        std::int64_t integer(std::string_view feature, std::string_view name, std::int64_t fallback, std::int64_t minimum, std::int64_t maximum);
        // Any number; fallback where it is not one.
        double real(std::string_view feature, std::string_view name, double fallback);
        std::string text(std::string_view feature, std::string_view name, std::string_view fallback);

        void setFlag(std::string_view feature, std::string_view name, bool setting);
        void setInteger(std::string_view feature, std::string_view name, std::int64_t setting);
        void setReal(std::string_view feature, std::string_view name, double setting);
        void setText(std::string_view feature, std::string_view name, std::string_view setting);

        // Writes the file where what was read or set changed it, through a temporary file
        // renamed over it.
        void save();

    private:
        nlohmann::json& value(std::string_view feature, std::string_view name);

        std::filesystem::path m_File;
        nlohmann::json m_Values = nlohmann::json::object();
        bool m_Changed = false;
    };
}
