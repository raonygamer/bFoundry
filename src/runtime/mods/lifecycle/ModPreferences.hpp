#pragma once
#include <filesystem>
#include <map>
#include <set>
#include <string>

namespace mods
{
    class ModPreferences
    {
    public:
        using Versions = std::map<std::string, std::string>;

        const Versions& versions() const
        {
            return m_Versions;
        }

        bool needsMigration() const
        {
            return m_Migrate;
        }

        bool load(const std::filesystem::path& directory);
        bool requested(const std::string& uuid, bool defaultEnabled) const;
        bool save(const std::set<std::string>& changes, bool enabled);
        bool save(const std::set<std::string>& changes, bool enabled, const Versions& versions);
        void rememberLegacy(const std::string& uuid);

    private:
        std::filesystem::path m_Directory;
        std::map<std::string, bool> m_Choices;
        Versions m_Versions;
        bool m_Legacy = false;
        bool m_Migrate = false;
    };
}
