#include <foundry/i18n/Catalog.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

namespace foundry::i18n
{
    namespace
    {
        constexpr std::string_view English = "en-US";

        bool validKey(std::string_view key)
        {
            const std::size_t slash = key.find('/');
            return slash != 0 && slash != std::string_view::npos && slash + 1 < key.size() && std::ranges::all_of(key, [](char c)
            {
                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == '/';
            });
        }

        bool owns(std::string_view id, std::string_view key)
        {
            return validKey(key) && key.starts_with(id) && key.size() > id.size() && key[id.size()] == '/';
        }

        // The file at relative in root, where it is one and stays in root.
        std::filesystem::path assetPath(const std::filesystem::path& root, const std::filesystem::path& relative)
        {
            if (relative.empty() || relative.is_absolute() || relative.has_root_name())
            {
                return {};
            }
            std::error_code error;
            const std::filesystem::path path = std::filesystem::weakly_canonical(root / relative, error);
            const std::filesystem::path tail = path.lexically_relative(std::filesystem::weakly_canonical(root, error));
            if (error || tail.empty() || *tail.begin() == ".." || !std::filesystem::is_regular_file(path, error))
            {
                return {};
            }
            return path;
        }
    }

    Catalog::Owner Catalog::attach(std::string id, std::filesystem::path directory)
    {
        std::scoped_lock lock(m_Mutex);
        if (id.empty() || std::ranges::any_of(m_Sources, [&id](const auto& source)
        {
            return source.second.ID == id;
        }))
        {
            return 0;
        }
        const Owner owner = ++m_Next;
        m_Sources.emplace(owner, Source{ std::move(id), std::move(directory), {} });
        return owner;
    }

    void Catalog::detach(Owner owner)
    {
        std::scoped_lock lock(m_Mutex);
        if (m_Sources.erase(owner) != 0)
        {
            rebuild();
        }
    }

    void Catalog::clear(Owner owner)
    {
        std::scoped_lock lock(m_Mutex);
        if (const auto source = m_Sources.find(owner); source != m_Sources.end())
        {
            source->second.Data = {};
            rebuild();
        }
    }

    bool Catalog::language(Owner owner, const LanguageInfo& info)
    {
        const std::string tag = Message::canonical(info.ID);
        const std::string parent = Message::canonical(info.Fallback);
        if (tag.empty() || info.Name.empty() || tag == parent || (!info.Fallback.empty() && parent.empty()) || (info.Domains & ~7u) != 0)
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        const auto source = m_Sources.find(owner);
        if (source == m_Sources.end())
        {
            return false;
        }
        source->second.Data.Languages[tag] = { tag, info.Name, parent, info.Domains };
        rebuild();
        return true;
    }

    bool Catalog::keys(Owner owner, std::span<const Text> keys)
    {
        std::scoped_lock lock(m_Mutex);
        const auto source = m_Sources.find(owner);
        if (source == m_Sources.end() || std::ranges::any_of(keys, [&source](const Text& key)
        {
            return !owns(source->second.ID, key.Key) || key.Value.empty();
        }))
        {
            return false;
        }
        for (const Text& key : keys)
        {
            source->second.Data.Keys.insert_or_assign(std::string(key.Key), std::string(key.Value));
        }
        rebuild();
        return true;
    }

    bool Catalog::translations(Owner owner, std::string_view language, std::span<const Text> translations, int priority)
    {
        const std::string tag = Message::canonical(language);
        if (tag.empty())
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        const auto source = m_Sources.find(owner);
        if (source == m_Sources.end() || std::ranges::any_of(translations, [](const Text& text)
        {
            return !validKey(text.Key) || text.Value.empty();
        }))
        {
            return false;
        }
        for (const Text& text : translations)
        {
            source->second.Data.Translations.insert_or_assign({ tag, std::string(text.Key) }, Value{ std::string(text.Value), priority });
        }
        rebuild();
        return true;
    }

    bool Catalog::resources(Owner owner, std::string_view language, std::span<const Resource> resources, int priority)
    {
        const std::string tag = Message::canonical(language);
        if (tag.empty())
        {
            return false;
        }
        std::scoped_lock lock(m_Mutex);
        const auto source = m_Sources.find(owner);
        if (source == m_Sources.end() || std::ranges::any_of(resources, [](const Resource& resource)
        {
            return !validKey(resource.Key) || resource.Path.empty() || (resource.Kind != Domain::GameText && resource.Kind != Domain::Speech && resource.Kind != Domain::Interface);
        }))
        {
            return false;
        }
        for (const Resource& resource : resources)
        {
            source->second.Data.Resources.insert_or_assign({ tag, std::string(resource.Key), resource.Kind }, Value{ std::string(resource.Path), priority });
        }
        rebuild();
        return true;
    }

    bool Catalog::asset(Owner owner, const std::filesystem::path& relative, std::string_view keyNamespace)
    {
        std::string id;
        std::filesystem::path directory;
        {
            std::scoped_lock lock(m_Mutex);
            const auto source = m_Sources.find(owner);
            if (source == m_Sources.end())
            {
                return false;
            }
            id = source->second.ID;
            directory = source->second.Directory;
        }
        const std::filesystem::path path = assetPath(directory, relative);
        if (path.empty())
        {
            return false;
        }
        try
        {
            std::ifstream file(path, std::ios::binary);
            const nlohmann::json document = nlohmann::json::parse(file);
            if (!document.is_object())
            {
                return false;
            }
            // The whole file, checked as it would be given, before any of it is kept.
            Catalog parsed;
            const Owner staging = parsed.attach(keyNamespace.empty() ? id : std::string(keyNamespace), directory);
            const int priority = document.value("priority", 0);
            for (const nlohmann::json& record : document.value("languages", nlohmann::json::array()))
            {
                const LanguageInfo info = { record.at("id").get<std::string>(), record.at("display_name").get<std::string>(), record.value("fallback", std::string()), record.value("domains", 0u) };
                if (!parsed.language(staging, info))
                {
                    return false;
                }
            }
            if (const auto keys = document.find("keys"); keys != document.end())
            {
                std::vector<Text> batch;
                for (const auto& [key, value] : keys->items())
                {
                    batch.push_back({ key, value.get_ref<const std::string&>() });
                }
                if (!keys->is_object() || !parsed.keys(staging, batch))
                {
                    return false;
                }
            }
            if (const auto languages = document.find("translations"); languages != document.end())
            {
                if (!languages->is_object())
                {
                    return false;
                }
                for (const auto& [tag, records] : languages->items())
                {
                    std::vector<Text> batch;
                    for (const auto& [key, value] : records.items())
                    {
                        batch.push_back({ key, value.get_ref<const std::string&>() });
                    }
                    if (!records.is_object() || !parsed.translations(staging, tag, batch, priority))
                    {
                        return false;
                    }
                }
            }
            for (const nlohmann::json& record : document.value("resources", nlohmann::json::array()))
            {
                const std::string domain = record.at("domain").get<std::string>();
                Domain kind = Domain::Interface;
                if (domain == "speech")
                {
                    kind = Domain::Speech;
                }
                else if (domain == "game_text")
                {
                    kind = Domain::GameText;
                }
                const std::string file = assetPath(directory, record.at("path").get<std::string>()).string();
                const std::string language = record.at("language").get<std::string>();
                const std::string key = record.at("key").get<std::string>();
                const Resource resource = { key, file, kind };
                if (file.empty() || (kind == Domain::Interface && domain != "interface") || !parsed.resources(staging, language, { &resource, 1 }, priority))
                {
                    return false;
                }
            }
            const Contribution& batch = parsed.m_Sources.at(staging).Data;
            std::scoped_lock lock(m_Mutex);
            const auto source = m_Sources.find(owner);
            if (source == m_Sources.end())
            {
                return false;
            }
            Contribution merged = source->second.Data;
            const auto merge = [](auto& target, const auto& incoming)
            {
                for (const auto& [key, value] : incoming)
                {
                    target.insert_or_assign(key, value);
                }
            };
            merge(merged.Keys, batch.Keys);
            merge(merged.Languages, batch.Languages);
            merge(merged.Translations, batch.Translations);
            merge(merged.Resources, batch.Resources);
            source->second.Data = std::move(merged);
            rebuild();
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    void Catalog::rebuild()
    {
        Contribution next;
        std::vector<const Source*> sources;
        for (const auto& [owner, source] : m_Sources)
        {
            sources.push_back(&source);
        }
        std::ranges::sort(sources, {}, &Source::ID);
        const auto merge = [](auto& target, const auto& incoming)
        {
            for (const auto& [key, value] : incoming)
            {
                const auto [kept, inserted] = target.try_emplace(key, value);
                if (!inserted && value.Priority > kept->second.Priority)
                {
                    kept->second = value;
                }
            }
        };
        for (const Source* source : sources)
        {
            for (const auto& [id, language] : source->Data.Languages)
            {
                LanguageInfo& record = next.Languages.try_emplace(id, language).first->second;
                record.Domains |= language.Domains;
                if (record.Fallback.empty())
                {
                    record.Fallback = language.Fallback;
                }
            }
            next.Keys.insert(source->Data.Keys.begin(), source->Data.Keys.end());
            merge(next.Translations, source->Data.Translations);
            merge(next.Resources, source->Data.Resources);
        }
        // A language has a domain where something is given for it.
        const auto mark = [&next](const std::string& tag, Domain domain)
        {
            next.Languages.try_emplace(tag, LanguageInfo{ tag, tag, {}, 0 }).first->second.Domains |= static_cast<std::uint32_t>(domain);
        };
        for (const auto& [id, value] : next.Translations)
        {
            mark(id.first, Domain::Interface);
        }
        for (const auto& [id, value] : next.Resources)
        {
            mark(std::get<0>(id), std::get<2>(id));
        }
        m_Index = std::move(next);
        m_Active = English;
        for (const std::string& id : fallback(m_Preferred))
        {
            if (const auto language = m_Index.Languages.find(id); language != m_Index.Languages.end() && language->second.Domains != 0)
            {
                m_Active = id;
                break;
            }
        }
        m_Revision.fetch_add(1, std::memory_order_acq_rel);
    }

    std::vector<std::string> Catalog::fallback(const std::string& tag) const
    {
        std::vector<std::string> chain;
        const auto append = [&](auto&& self, const std::string& id) -> void
        {
            if (id.empty() || std::ranges::find(chain, id) != chain.end())
            {
                return;
            }
            chain.push_back(id);
            if (const auto language = m_Index.Languages.find(id); language != m_Index.Languages.end())
            {
                self(self, language->second.Fallback);
            }
            if (const std::size_t dash = id.rfind('-'); dash != std::string::npos)
            {
                self(self, id.substr(0, dash));
            }
        };
        append(append, tag);
        append(append, std::string(English));
        return chain;
    }

    std::vector<LanguageInfo> Catalog::languages() const
    {
        std::scoped_lock lock(m_Mutex);
        std::vector<LanguageInfo> result;
        for (const auto& [id, info] : m_Index.Languages)
        {
            result.push_back(info);
        }
        return result;
    }

    std::string Catalog::active() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_Active;
    }

    void Catalog::prefer(std::string tag)
    {
        std::scoped_lock lock(m_Mutex);
        if (tag != m_Preferred)
        {
            m_Preferred = std::move(tag);
            rebuild();
        }
    }

    std::map<std::string, std::string, std::less<>> Catalog::defaults() const
    {
        std::scoped_lock lock(m_Mutex);
        return m_Index.Keys;
    }

    bool Catalog::hasKey(std::string_view key) const
    {
        std::scoped_lock lock(m_Mutex);
        return m_Index.Keys.contains(key);
    }

    bool Catalog::hasTranslation(std::string_view language, std::string_view key) const
    {
        const std::string tag = Message::canonical(language);
        std::scoped_lock lock(m_Mutex);
        return m_Index.Translations.contains(std::pair(tag, std::string(key)));
    }

    std::string Catalog::text(std::string_view language, std::string_view key, std::span<const MessageArgument> arguments, bool& found) const
    {
        found = false;
        const std::string tag = Message::canonical(language);
        std::string pattern;
        std::string base;
        {
            std::scoped_lock lock(m_Mutex);
            const auto english = m_Index.Keys.find(key);
            if (english == m_Index.Keys.end())
            {
                return std::string(key);
            }
            found = true;
            base = english->second;
            for (const std::string& id : fallback(tag.empty() ? m_Active : tag))
            {
                if (const auto translation = m_Index.Translations.find(std::pair(id, std::string(key))); translation != m_Index.Translations.end())
                {
                    pattern = translation->second.Text;
                    break;
                }
            }
        }
        if (pattern.empty())
        {
            pattern = base;
        }
        if (arguments.empty() && pattern.find_first_of("{'") == std::string::npos)
        {
            return pattern;
        }
        if (std::optional<std::string> formatted = Message::format(pattern, arguments))
        {
            return *formatted;
        }
        if (pattern != base)
        {
            if (std::optional<std::string> formatted = Message::format(base, arguments))
            {
                return *formatted;
            }
        }
        return base;
    }

    std::string Catalog::resource(std::string_view language, std::string_view key, Domain kind) const
    {
        const std::string tag = Message::canonical(language);
        std::scoped_lock lock(m_Mutex);
        for (const std::string& id : fallback(tag.empty() ? m_Active : tag))
        {
            if (const auto resource = m_Index.Resources.find(std::tuple(id, std::string(key), kind)); resource != m_Index.Resources.end())
            {
                return resource->second.Text;
            }
        }
        return {};
    }
}
