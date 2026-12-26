#include <foundry/i18n/Catalog.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <runner/package/Input.hpp>

namespace foundry::i18n
{
    namespace
    {
        constexpr std::string_view English = "en-US"; ///< Last-resort language tag and initial selection.

        /// Checks the owner separator and allowed lowercase spelling.
        ///
        /// @param key Qualified catalog key.
        /// @return True for a qualified key with a nonempty owner and suffix.
        bool IsValidKey(std::string_view key)
        {
            const std::size_t slash = key.find('/');
            return slash != 0 && slash != std::string_view::npos && slash + 1 < key.size() && std::ranges::all_of(key, [](char c)
            {
                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == '/';
            });
        }

        /// Tests both validity and the complete owner prefix.
        ///
        /// @param id Unique source namespace, usually a mod ID.
        /// @param key Qualified catalog key.
        /// @return True if the key belongs to this source.
        bool Owns(std::string_view id, std::string_view key)
        {
            return IsValidKey(key) && key.starts_with(id) && key.size() > id.size() && key[id.size()] == '/';
        }

        /// Resolves a package file while checking directory containment.
        ///
        /// @param root Package directory.
        /// @param relative Untrusted relative asset path.
        /// @return Canonical regular file or an empty path for an invalid, missing or external file.
        runner::package::Path AssetPath(const runner::package::Path& root, const std::filesystem::path& relative)
        {
            if (relative.empty() || relative.has_root_path() || std::ranges::contains(relative, std::filesystem::path("..")))
            {
                return {};
            }
            if (root.IsArchived())
            {
                const auto member = root / relative;
                if (member.IsFile())
                    return member;
                return {};
            }
            std::error_code error;
            const std::filesystem::path path = std::filesystem::weakly_canonical(root.GetPath() / relative, error);
            const std::filesystem::path tail = path.lexically_relative(std::filesystem::weakly_canonical(root.GetPath(), error));
            if (error || tail.empty() || *tail.begin() == ".." || !std::filesystem::is_regular_file(path, error))
            {
                return {};
            }
            return path;
        }
    }

    Catalog::Owner Catalog::Attach(std::string id, runner::package::Path directory)
    {
        std::scoped_lock lock(mutex);
        if (id.empty() || std::ranges::any_of(sources, [&id](const auto& source)
        {
            return source.second.ID == id;
        }))
        {
            return 0;
        }
        const Owner owner = ++next;
        sources.emplace(owner, Source{ std::move(id), std::move(directory), {} });
        return owner;
    }

    void Catalog::Detach(Owner owner)
    {
        std::scoped_lock lock(mutex);
        if (sources.erase(owner) != 0)
        {
            Rebuild();
        }
    }

    void Catalog::Clear(Owner owner)
    {
        std::scoped_lock lock(mutex);
        if (const auto source = sources.find(owner); source != sources.end())
        {
            source->second.Data = {};
            Rebuild();
        }
    }

    bool Catalog::AddLanguage(Owner owner, const LanguageInfo& info)
    {
        const std::string tag = Message::Canonical(info.ID);
        const std::string parent = Message::Canonical(info.Fallback);
        if (tag.empty() || info.Name.empty() || tag == parent || (!info.Fallback.empty() && parent.empty()) || (info.Domains & ~7u) != 0)
        {
            return false;
        }
        std::scoped_lock lock(mutex);
        const auto source = sources.find(owner);
        if (source == sources.end())
        {
            return false;
        }
        source->second.Data.Languages[tag] = { tag, info.Name, parent, info.Domains };
        Rebuild();
        return true;
    }

    bool Catalog::Keys(Owner owner, std::span<const Text> keys)
    {
        std::scoped_lock lock(mutex);
        const auto source = sources.find(owner);
        if (source == sources.end() || std::ranges::any_of(keys, [&source](const Text& key)
        {
            return !Owns(source->second.ID, key.Key) || key.Value.empty();
        }))
        {
            return false;
        }
        for (const Text& key : keys)
        {
            source->second.Data.Keys.insert_or_assign(std::string(key.Key), std::string(key.Value));
        }
        Rebuild();
        return true;
    }

    bool Catalog::Translations(Owner owner, std::string_view language, std::span<const Text> translations, int priority)
    {
        const std::string tag = Message::Canonical(language);
        if (tag.empty())
        {
            return false;
        }
        std::scoped_lock lock(mutex);
        const auto source = sources.find(owner);
        if (source == sources.end() || std::ranges::any_of(translations, [](const Text& text)
        {
            return !IsValidKey(text.Key) || text.Value.empty();
        }))
        {
            return false;
        }
        for (const Text& text : translations)
        {
            source->second.Data.Translations.insert_or_assign({ tag, std::string(text.Key) }, Value{ std::string(text.Value), priority });
        }
        Rebuild();
        return true;
    }

    bool Catalog::Resources(Owner owner, std::string_view language, std::span<const Resource> resources, int priority)
    {
        const std::string tag = Message::Canonical(language);
        if (tag.empty())
        {
            return false;
        }
        std::scoped_lock lock(mutex);
        const auto source = sources.find(owner);
        if (source == sources.end() || std::ranges::any_of(resources, [](const Resource& resource)
        {
            return !IsValidKey(resource.Key) || resource.Path.IsEmpty() || (resource.Kind != Domain::GameText && resource.Kind != Domain::Speech && resource.Kind != Domain::Interface);
        }))
        {
            return false;
        }
        for (const Resource& resource : resources)
        {
            source->second.Data.Resources.insert_or_assign({ tag, std::string(resource.Key), resource.Kind }, ResourceValue{ resource.Path, priority });
        }
        Rebuild();
        return true;
    }

    bool Catalog::Asset(Owner owner, const std::filesystem::path& relative, std::string_view keyNamespace)
    {
        std::string id;
        runner::package::Path directory;
        {
            std::scoped_lock lock(mutex);
            const auto source = sources.find(owner);
            if (source == sources.end())
            {
                return false;
            }
            id = source->second.ID;
            directory = source->second.Directory;
        }
        const auto path = AssetPath(directory, relative);
        if (path.IsEmpty())
        {
            return false;
        }
        try
        {
            runner::package::Input file(path);
            const nlohmann::json document = nlohmann::json::parse(file);
            if (!document.is_object())
            {
                return false;
            }
            // The whole file, checked as it would be given, before any of it is kept.
            Catalog parsed;
            const Owner staging = parsed.Attach(keyNamespace.empty() ? id : std::string(keyNamespace), directory);
            const int priority = document.value("priority", 0);
            for (const nlohmann::json& record : document.value("languages", nlohmann::json::array()))
            {
                const LanguageInfo info = { record.at("id").get<std::string>(), record.at("display_name").get<std::string>(), record.value("fallback", std::string()), record.value("domains", 0u) };
                if (!parsed.AddLanguage(staging, info))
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
                if (!keys->is_object() || !parsed.Keys(staging, batch))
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
                    if (!records.is_object() || !parsed.Translations(staging, tag, batch, priority))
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
                const auto resourceFile = AssetPath(directory, record.at("path").get<std::string>());
                const std::string language = record.at("language").get<std::string>();
                const std::string key = record.at("key").get<std::string>();
                const Resource resource = { key, resourceFile, kind };
                if (resourceFile.IsEmpty() || (kind == Domain::Interface && domain != "interface") || !parsed.Resources(staging, language, { &resource, 1 }, priority))
                {
                    return false;
                }
            }
            const Contribution& batch = parsed.sources.at(staging).Data;
            std::scoped_lock lock(mutex);
            const auto source = sources.find(owner);
            if (source == sources.end())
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
            Rebuild();
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    void Catalog::Rebuild()
    {
        Contribution combined;
        std::vector<const Source*> ordered;
        for (const auto& [owner, source] : sources)
        {
            ordered.push_back(&source);
        }
        std::ranges::sort(ordered, {}, &Source::ID);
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
        for (const Source* source : ordered)
        {
            for (const auto& [id, language] : source->Data.Languages)
            {
                LanguageInfo& record = combined.Languages.try_emplace(id, language).first->second;
                record.Domains |= language.Domains;
                if (record.Fallback.empty())
                {
                    record.Fallback = language.Fallback;
                }
            }
            combined.Keys.insert(source->Data.Keys.begin(), source->Data.Keys.end());
            merge(combined.Translations, source->Data.Translations);
            merge(combined.Resources, source->Data.Resources);
        }
        // A language has a domain where something is given for it.
        const auto mark = [&combined](const std::string& tag, Domain domain)
        {
            combined.Languages.try_emplace(tag, LanguageInfo{ tag, tag, {}, 0 }).first->second.Domains |= static_cast<std::uint32_t>(domain);
        };
        for (const auto& [id, value] : combined.Translations)
        {
            mark(id.first, Domain::Interface);
        }
        for (const auto& [id, value] : combined.Resources)
        {
            mark(std::get<0>(id), std::get<2>(id));
        }
        index = std::move(combined);
        active = English;
        for (const std::string& id : Fallback(preferred))
        {
            if (const auto language = index.Languages.find(id); language != index.Languages.end() && language->second.Domains != 0)
            {
                active = id;
                break;
            }
        }
        revision.fetch_add(1, std::memory_order_acq_rel);
    }

    std::vector<std::string> Catalog::Fallback(const std::string& tag) const
    {
        std::vector<std::string> chain;
        const auto append = [&](auto&& self, const std::string& id) -> void
        {
            if (id.empty() || std::ranges::find(chain, id) != chain.end())
            {
                return;
            }
            chain.push_back(id);
            if (const auto language = index.Languages.find(id); language != index.Languages.end())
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

    std::vector<LanguageInfo> Catalog::GetLanguages() const
    {
        std::scoped_lock lock(mutex);
        std::vector<LanguageInfo> result;
        for (const auto& [id, info] : index.Languages)
        {
            result.push_back(info);
        }
        return result;
    }

    std::string Catalog::GetActive() const
    {
        std::scoped_lock lock(mutex);
        return active;
    }

    void Catalog::Prefer(std::string tag)
    {
        std::scoped_lock lock(mutex);
        if (tag != preferred)
        {
            preferred = std::move(tag);
            Rebuild();
        }
    }

    std::map<std::string, std::string, std::less<>> Catalog::GetDefaults() const
    {
        std::scoped_lock lock(mutex);
        return index.Keys;
    }

    bool Catalog::HasKey(std::string_view key) const
    {
        std::scoped_lock lock(mutex);
        return index.Keys.contains(key);
    }

    bool Catalog::HasTranslation(std::string_view language, std::string_view key) const
    {
        const std::string tag = Message::Canonical(language);
        std::scoped_lock lock(mutex);
        return index.Translations.contains(std::pair(tag, std::string(key)));
    }

    std::string Catalog::GetText(std::string_view language, std::string_view key, std::span<const MessageArgument> arguments, bool& found) const
    {
        found = false;
        const std::string tag = Message::Canonical(language);
        std::string pattern;
        std::string base;
        {
            std::scoped_lock lock(mutex);
            const auto english = index.Keys.find(key);
            if (english == index.Keys.end())
            {
                return std::string(key);
            }
            found = true;
            base = english->second;
            for (const std::string& id : Fallback(tag.empty() ? active : tag))
            {
                if (const auto translation = index.Translations.find(std::pair(id, std::string(key))); translation != index.Translations.end())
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
        if (std::optional<std::string> formatted = Message::Format(pattern, arguments))
        {
            return *formatted;
        }
        if (pattern != base)
        {
            if (std::optional<std::string> formatted = Message::Format(base, arguments))
            {
                return *formatted;
            }
        }
        return base;
    }

    runner::package::Path Catalog::GetResourcePath(std::string_view language, std::string_view key, Domain kind) const
    {
        const std::string tag = Message::Canonical(language);
        std::scoped_lock lock(mutex);
        for (const std::string& id : Fallback(tag.empty() ? active : tag))
        {
            if (const auto resource = index.Resources.find(std::tuple(id, std::string(key), kind)); resource != index.Resources.end())
            {
                return resource->second.File;
            }
        }
        return {};
    }
}
