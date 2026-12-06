#include <blackout/mods/ModPreferences.hpp>

#include <blackout/Logger.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace blackout::mods
{
    namespace
    {
        std::string lowercase(std::string text)
        {
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            return text;
        }
    }

    ModPreferences ModPreferences::load(const std::filesystem::path& mods)
    {
        ModPreferences preferences;
        const std::filesystem::path path = mods / "enabled.json";
        std::ifstream input(path);
        if (!input)
        {
            return preferences;
        }
        const nlohmann::json document = nlohmann::json::parse(input, nullptr, false);
        const auto section = [&document](const char* name)
        {
            return document.is_object() && document.contains(name) && document.at(name).is_object() ? &document.at(name) : nullptr;
        };
        if (document.is_discarded() || !document.is_object())
        {
            Logger::warn("mods: {}: not a JSON object, using defaults", path.string());
            return preferences;
        }
        if (const nlohmann::json* enabled = section("enabled"))
        {
            for (const auto& [uuid, on] : enabled->items())
            {
                if (on.is_boolean())
                {
                    preferences.m_Enabled.emplace(lowercase(uuid), on.get<bool>());
                }
            }
        }
        if (const nlohmann::json* versions = section("versions"))
        {
            for (const auto& [uuid, version] : versions->items())
            {
                if (version.is_string())
                {
                    preferences.m_Versions.emplace(lowercase(uuid), version.get<std::string>());
                }
            }
        }
        return preferences;
    }

    bool ModPreferences::enabled(const std::string& uuid, bool byDefault) const
    {
        const auto found = m_Enabled.find(uuid);
        return found == m_Enabled.end() ? byDefault : found->second;
    }

    const std::string* ModPreferences::pinnedVersion(const std::string& uuid) const
    {
        const auto found = m_Versions.find(uuid);
        return found == m_Versions.end() ? nullptr : &found->second;
    }

    void ModPreferences::setEnabled(const std::string& uuid, bool on)
    {
        m_Enabled[lowercase(uuid)] = on;
    }

    void ModPreferences::pin(const std::string& uuid, std::string version)
    {
        m_Versions[lowercase(uuid)] = std::move(version);
    }

    bool ModPreferences::save(const std::filesystem::path& mods) const
    {
        const std::filesystem::path path = mods / "enabled.json";
        const std::filesystem::path temporary = mods / "enabled.json.tmp";
        const nlohmann::json document = { { "enabled", m_Enabled }, { "versions", m_Versions } };
        {
            std::ofstream output(temporary, std::ios::trunc);
            output << document.dump(2) << '\n';
            if (!output.flush())
            {
                Logger::error("mods: write failed: {}", temporary.string());
                return false;
            }
        }
        std::error_code error;
        std::filesystem::rename(temporary, path, error);
        if (error)
        {
            Logger::error("mods: replace failed: {}: {}", path.string(), error.message());
            return false;
        }
        return true;
    }
}
