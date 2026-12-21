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
        if (document.is_discarded() || !document.is_object())
        {
            Logger::Warn("mods: {}: not JSON object, defaults used", path.string());
            return preferences;
        }
        if (const auto enabled = document.find("enabled"); enabled != document.end() && enabled->is_object())
        {
            for (const auto& [uuid, on] : enabled->items())
            {
                if (on.is_boolean())
                {
                    preferences.enabled.emplace(Lowercase(uuid), on.get<bool>());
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

    void ModPreferences::SetEnabled(const std::string& uuid, bool on)
    {
        enabled[Lowercase(uuid)] = on;
    }

    bool ModPreferences::Save(const std::filesystem::path& mods) const
    {
        const std::filesystem::path path = mods / "enabled.json";
        const std::filesystem::path temporary = mods / "enabled.json.tmp";
        const nlohmann::json document = { { "enabled", enabled } };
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
