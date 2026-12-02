#include "runtime/mods/lifecycle/ModPreferences.hpp"
#include "runtime/mods/preferences/JSONDocument.hpp"
#include <fstream>

namespace mods
{
    namespace
    {
        using JSON = JSONDocument::JSON;
        using Result = JSONDocument::Result;

        bool validSections(const JSON& document)
        {
            return (!document.contains("enabled") || document.at("enabled").is_object()) &&
                   (!document.contains("versions") || document.at("versions").is_object());
        }

        void readSections(const JSON& data, std::map<std::string, bool>& choices, ModPreferences::Versions& versions)
        {
            if (data.contains("enabled"))
                for (const auto& [uuid, state] : data.at("enabled").items())
                    if (state.is_boolean())
                        choices.emplace(uuid, state.get<bool>());
            if (data.contains("versions"))
                for (const auto& [uuid, version] : data.at("versions").items())
                    if (version.is_string())
                        versions.emplace(uuid, version.get<std::string>());
        }

        bool isMissing(const std::filesystem::path& path)
        {
            std::error_code error;
            return !std::filesystem::exists(path, error) && !error;
        }
    }

    bool ModPreferences::load(const std::filesystem::path& directory)
    {
        m_Directory = directory;
        m_Choices.clear();
        m_Versions.clear();
        m_Legacy = false;
        m_Migrate = false;
        JSON data;
        switch (JSONDocument::read(directory / "enabled.json", data))
        {
        case Result::Success:
            if (!validSections(data))
                return false;
            readSections(data, m_Choices, m_Versions);
            return true;
        case Result::Missing:
            break;
        default:
            return false;
        }
        const auto preferences = directory / "preferences.txt";
        std::ifstream current(preferences);
        if (current)
        {
            decltype(m_Choices) choices;
            Versions versions;
            for (std::string line; std::getline(current, line);)
            {
                if (line.ends_with('\r'))
                    line.pop_back();
                if (line.starts_with('@'))
                {
                    const auto split = line.find(' ');
                    if (split != line.npos && split > 1 && split + 1 < line.size())
                        versions[line.substr(1, split - 1)] = line.substr(split + 1);
                }
                else if (line.size() > 1 && (line.front() == '+' || line.front() == '-'))
                    choices[line.substr(1)] = line.front() == '+';
            }
            if (!current.eof() || current.bad())
                return false;
            m_Choices = std::move(choices);
            m_Versions = std::move(versions);
            m_Migrate = true;
            return true;
        }
        if (!isMissing(preferences))
            return false;

        const auto enabled = directory / "enabled.txt";
        std::ifstream legacy(enabled);
        if (!legacy)
            return isMissing(enabled);
        decltype(m_Choices) choices;
        for (std::string uuid; std::getline(legacy, uuid);)
        {
            if (uuid.ends_with('\r'))
                uuid.pop_back();
            if (!uuid.empty())
                choices[uuid] = true;
        }
        if (!legacy.eof() || legacy.bad())
            return false;
        m_Choices = std::move(choices);
        m_Legacy = m_Migrate = true;
        return true;
    }

    void ModPreferences::rememberLegacy(const std::string& uuid)
    {
        if (m_Legacy)
            m_Choices.try_emplace(uuid, false);
    }

    bool ModPreferences::requested(const std::string& uuid, bool defaultEnabled) const
    {
        auto it = m_Choices.find(uuid);
        return it == m_Choices.end() ? defaultEnabled : it->second;
    }

    bool ModPreferences::save(const std::set<std::string>& changes, bool enabled)
    {
        return save(changes, enabled, m_Versions);
    }

    bool ModPreferences::save(const std::set<std::string>& changes, bool enabled, const Versions& versions)
    {
        decltype(m_Choices) nextChoices;
        Versions nextVersions;
        const auto saved = JSONDocument::update(m_Directory / "enabled.json", [&](JSON& data)
        {
            if (!validSections(data))
                return false;
            auto& states = data["enabled"];
            auto& pins = data["versions"];
            if (states.is_null())
                states = JSON::object();
            if (pins.is_null())
                pins = JSON::object();
            if (m_Migrate)
            {
                for (const auto& [uuid, choice] : m_Choices)
                    if (!states.contains(uuid))
                        states[uuid] = choice;
            }
            for (const auto& uuid : changes)
                states[uuid] = enabled;
            for (const auto& [uuid, prior] : m_Versions)
                if (!versions.contains(uuid) && pins.contains(uuid) && pins.at(uuid) == prior)
                    pins.erase(uuid);
            for (const auto& [uuid, version] : versions)
                if ((m_Migrate && !pins.contains(uuid)) || !m_Versions.contains(uuid) || m_Versions.at(uuid) != version)
                    pins[uuid] = version;
            readSections(data, nextChoices, nextVersions);
            return true;
        });
        if (saved != Result::Success)
            return false;
        m_Migrate = false;
        m_Versions.swap(nextVersions);
        m_Choices.swap(nextChoices);
        m_Legacy = false;
        return true;
    }
}
