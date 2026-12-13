#include <foundry/mods/ModPreferences.hpp>

#include <foundry/Logger.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace foundry::mods
{
    namespace
    {
        /// Normalizes a key for storage.
        ///
        /// @param text UUID as read or supplied by the caller.
        /// @return The lowercase spelling.
        std::string Lowercase(std::string text)
        {
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            return text;
        }
    }

    ModPreferences ModPreferences::Load(const std::filesystem::path& mods)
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
            Logger::Warn("mods: {}: not JSON object, defaults used", path.string());
            return preferences;
        }
        if (const nlohmann::json* enabled = section("enabled"))
        {
            for (const auto& [uuid, on] : enabled->items())
            {
                if (on.is_boolean())
                {
                    preferences.enabled.emplace(Lowercase(uuid), on.get<bool>());
                }
            }
        }
        if (const nlohmann::json* versions = section("versions"))
        {
            for (const auto& [uuid, version] : versions->items())
            {
                if (version.is_string())
                {
                    preferences.versions.emplace(Lowercase(uuid), version.get<std::string>());
                }
            }
        }
        return preferences;
    }

    bool ModPreferences::IsEnabled(const std::string& uuid, bool byDefault) const
    {
        const auto found = enabled.find(uuid);
        return found == enabled.end() ? byDefault : found->second;
    }

    const std::string* ModPreferences::PinnedVersion(const std::string& uuid) const
    {
        const auto found = versions.find(uuid);
        return found == versions.end() ? nullptr : &found->second;
    }

    void ModPreferences::SetEnabled(const std::string& uuid, bool on)
    {
        enabled[Lowercase(uuid)] = on;
    }

    void ModPreferences::Pin(const std::string& uuid, std::string version)
    {
        versions[Lowercase(uuid)] = std::move(version);
    }

    bool ModPreferences::Save(const std::filesystem::path& mods) const
    {
        const std::filesystem::path path = mods / "enabled.json";
        const std::filesystem::path temporary = mods / "enabled.json.tmp";
        const nlohmann::json document = { { "enabled", enabled }, { "versions", versions } };
        {
            std::ofstream output(temporary, std::ios::trunc);
            output << document.dump(2) << '\n';
            if (!output.flush())
            {
                Logger::Error("mods: write failed: {}", temporary.string());
                return false;
            }
        }
        std::error_code error;
        std::filesystem::rename(temporary, path, error);
        if (error)
        {
            Logger::Error("mods: replace failed: {}: {}", path.string(), error.message());
            return false;
        }
        return true;
    }
}
