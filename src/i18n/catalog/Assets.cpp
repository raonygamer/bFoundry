#include "Catalog.hpp"
#include "Message.hpp"
#include <fstream>
#include <json.hpp>

namespace localization
{
    namespace
    {
        std::filesystem::path assetPath(const std::filesystem::path& root, const std::string& file)
        {
            const auto relative = std::filesystem::u8path(file);
            if (relative.empty() || relative.is_absolute() || relative.has_root_name())
                return {};
            const auto path = std::filesystem::weakly_canonical(root / relative);
            const auto tail = path.lexically_relative(std::filesystem::weakly_canonical(root));
            if (tail.empty() || *tail.begin() == ".." || !std::filesystem::is_regular_file(path))
                return {};
            return path;
        }
    }

    bool Catalog::asset(Owner owner, const char* relative, std::string_view keyNamespace)
    {
        if (!relative)
            return false;
        Source source;
        {
            std::lock_guard lock(m_Mutex);
            auto it = m_Sources.find(owner);
            if (it == m_Sources.end())
                return false;
            source.ID = it->second.ID;
            source.Directory = it->second.Directory;
        }
        try
        {
            auto filename = assetPath(source.Directory, relative);
            if (filename.empty())
                return false;
            std::ifstream file(filename, std::ios::binary);
            auto doc = nlohmann::json::parse(file);
            if (!doc.is_object())
                return false;
            // Validate the entire batch with the same registration rules before publishing it.
            Catalog parsed;
            auto staging = parsed.attach(keyNamespace.empty() ? source.ID : std::string(keyNamespace), source.Directory);
            for (const auto& record : doc.value("languages", nlohmann::json::array()))
            {
                auto tag = record.at("id").get<std::string>(), name = record.at("display_name").get<std::string>(), parent = record.value("fallback", std::string{});
                if (!parsed.language(staging, { tag.c_str(), name.c_str(), parent.c_str(), record.value("domains", 0u) }))
                    return false;
            }
            if (auto keys = doc.find("keys"); keys != doc.end())
            {
                if (!keys->is_object())
                    return false;
                std::vector<blackout::TextKey> batch;
                for (const auto& [id, value] : keys->items())
                    batch.push_back({ id.c_str(), value.get_ref<const std::string&>().c_str() });
                if (!parsed.keys(staging, batch))
                    return false;
            }
            if (auto langs = doc.find("translations"); langs != doc.end())
            {
                if (!langs->is_object())
                    return false;
                for (const auto& [tag, records] : langs->items())
                {
                    if (!records.is_object())
                        return false;
                    std::vector<blackout::Translation> batch;
                    for (const auto& [id, value] : records.items())
                        batch.push_back({ id.c_str(), value.get_ref<const std::string&>().c_str() });
                    if (!parsed.translations(staging, tag.c_str(), batch, doc.value("priority", 0)))
                        return false;
                }
            }
            for (const auto& record : doc.value("resources", nlohmann::json::array()))
            {
                auto tag = record.at("language").get<std::string>(), id = record.at("key").get<std::string>(), domain = record.at("domain").get<std::string>();
                auto path = assetPath(source.Directory, record.at("path").get<std::string>()).u8string();
                if (path.empty())
                    return false;
                using enum blackout::LocalizationDomain;
                auto kind = domain == "speech" ? Speech : domain == "game_text" ? GameText
                                                                                : Interface;
                if (kind == Interface && domain != "interface")
                    return false;
                const blackout::LanguageResource value{ id.c_str(), reinterpret_cast<const char*>(path.c_str()), kind };
                if (!parsed.resources(staging, tag.c_str(), { &value, 1 }, doc.value("priority", 0)))
                    return false;
            }
            auto& batch = parsed.m_Sources.at(staging).Data;
            std::lock_guard lock(m_Mutex);
            auto it = m_Sources.find(owner);
            if (it == m_Sources.end())
                return false;
            auto merged = it->second.Data;
            auto merge = [](auto& target, const auto& incoming)
            {
                for (const auto& [key, value] : incoming) target.insert_or_assign(key, value);
            };
            merge(merged.Keys, batch.Keys);
            merge(merged.Languages, batch.Languages);
            merge(merged.Translations, batch.Translations);
            merge(merged.Resources, batch.Resources);
            it->second.Data = std::move(merged);
            rebuild();
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }
}
