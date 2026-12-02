#include "Catalog.hpp"
#include "Message.hpp"
#include <algorithm>

namespace localization
{
    namespace
    {
        bool validKey(const char* key)
        {
            if (!key || !*key)
                return false;
            std::string_view value(key);
            auto slash = value.find('/');
            return slash != 0 && slash != value.npos && slash + 1 < value.size() &&
                   std::ranges::all_of(value, [](char c)
            {
                return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == '/';
            });
        }

        bool owns(std::string_view id, const char* key)
        {
            return validKey(key) && std::string_view(key).starts_with(id) && key[id.size()] == '/';
        }
    }

    Catalog& Catalog::instance()
    {
        static Catalog s_Catalog;
        return s_Catalog;
    }

    Catalog::Owner Catalog::attach(std::string id, std::filesystem::path directory)
    {
        std::lock_guard lock(m_Mutex);
        if (id.empty() || std::ranges::any_of(m_Sources, [&](const auto& pair)
        {
            return pair.second.ID == id;
        }))
            return 0;
        const auto owner = ++m_Next;
        m_Sources.emplace(owner, Source{ std::move(id), std::move(directory), {} });
        return owner;
    }

    void Catalog::detach(Owner owner)
    {
        std::lock_guard lock(m_Mutex);
        if (m_Sources.erase(owner))
            rebuild();
    }

    void Catalog::clear(Owner owner)
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Sources.find(owner);
        if (it == m_Sources.end())
            return;
        it->second.Data = {};
        rebuild();
    }

    bool Catalog::language(Owner owner, const blackout::Language& value)
    {
        auto tag = Message::canonical(value.ID);
        auto parent = Message::canonical(value.Fallback);
        if (tag.empty() || !value.DisplayName || !*value.DisplayName || tag == parent ||
            (value.Fallback && *value.Fallback && parent.empty()) || (value.Domains & ~7u))
            return false;
        std::lock_guard lock(m_Mutex);
        auto it = m_Sources.find(owner);
        if (it == m_Sources.end())
            return false;
        it->second.Data.Languages[tag] = { tag, value.DisplayName, parent, value.Domains };
        rebuild();
        return true;
    }

    bool Catalog::keys(Owner owner, std::span<const blackout::TextKey> values)
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Sources.find(owner);
        if (it == m_Sources.end())
            return false;
        for (const auto& key : values)
            if (!owns(it->second.ID, key.ID) || !key.Default || !*key.Default)
                return false;
        for (const auto& key : values) it->second.Data.Keys[key.ID] = key.Default;
        rebuild();
        return true;
    }

    bool Catalog::translations(Owner owner, const char* language, std::span<const blackout::Translation> values, int priority)
    {
        auto tag = Message::canonical(language);
        if (tag.empty())
            return false;
        std::lock_guard lock(m_Mutex);
        auto it = m_Sources.find(owner);
        if (it == m_Sources.end())
            return false;
        for (const auto& value : values)
            if (!validKey(value.Key) || !value.Pattern || !*value.Pattern)
                return false;
        for (const auto& value : values) it->second.Data.Translations[{ tag, value.Key }] = { value.Pattern, priority };
        rebuild();
        return true;
    }

    bool Catalog::resources(Owner owner, const char* language, std::span<const blackout::LanguageResource> values, int priority)
    {
        auto tag = Message::canonical(language);
        if (tag.empty())
            return false;
        std::lock_guard lock(m_Mutex);
        auto it = m_Sources.find(owner);
        if (it == m_Sources.end())
            return false;
        for (const auto& value : values)
            if (!validKey(value.Key) || !value.Path || !*value.Path ||
                (value.Domain != blackout::LocalizationDomain::GameText && value.Domain != blackout::LocalizationDomain::Speech && value.Domain != blackout::LocalizationDomain::Interface))
                return false;
        for (const auto& value : values) it->second.Data.Resources[{ tag, value.Key, value.Domain }] = { value.Path, priority };
        rebuild();
        return true;
    }

    void Catalog::rebuild()
    {
        Contribution next;
        std::vector<const Source*> sources;
        for (auto& [owner, source] : m_Sources) sources.push_back(&source);
        std::ranges::sort(sources, {}, &Source::ID);
        auto merge = [](auto& dest, const auto& source)
        {
            for (const auto& [key, value] : source)
            {
                auto [it, inserted] = dest.try_emplace(key, value);
                if (!inserted && value.Priority > it->second.Priority)
                    it->second = value;
            }
        };
        for (const auto* source : sources)
        {
            for (const auto& [id, language] : source->Data.Languages)
            {
                auto& record = next.Languages.try_emplace(id, language).first->second;
                record.Domains |= language.Domains;
                if (record.Fallback.empty())
                    record.Fallback = language.Fallback;
            }
            next.Keys.insert(source->Data.Keys.begin(), source->Data.Keys.end());
            merge(next.Translations, source->Data.Translations);
            merge(next.Resources, source->Data.Resources);
        }
        auto mark = [&](const std::string& tag, blackout::LocalizationDomain domain)
        {
            auto& record = next.Languages.try_emplace(tag, LanguageInfo{ tag, tag, {} }).first->second;
            record.Domains |= static_cast<std::uint32_t>(domain);
        };
        for (const auto& [id, value] : next.Translations) mark(id.first, blackout::LocalizationDomain::Interface);
        for (const auto& [id, value] : next.Resources) mark(std::get<0>(id), std::get<2>(id));
        m_Index = std::move(next);
        m_Active = "en-US";
        for (const auto& id : fallback(m_Preferred))
            if (auto it = m_Index.Languages.find(id); it != m_Index.Languages.end() && it->second.Domains)
            {
                m_Active = id;
                break;
            }
        ++m_Revision;
    }

    std::vector<std::string> Catalog::fallback(std::string tag) const
    {
        std::vector<std::string> chain;
        auto append = [&](auto&& visit, const std::string& id) -> void
        {
            if (id.empty() || std::ranges::find(chain, id) != chain.end())
                return;
            chain.push_back(id);
            if (auto it = m_Index.Languages.find(id); it != m_Index.Languages.end())
                visit(visit, it->second.Fallback);
            auto pos = id.rfind('-');
            if (pos != id.npos)
                visit(visit, id.substr(0, pos));
        };
        append(append, tag);
        append(append, "en-US");
        return chain;
    }

    std::vector<LanguageInfo> Catalog::languages() const
    {
        std::lock_guard lock(m_Mutex);
        std::vector<LanguageInfo> result;
        for (const auto& [id, info] : m_Index.Languages) result.push_back(info);
        return result;
    }

    std::string Catalog::active() const
    {
        std::lock_guard lock(m_Mutex);
        return m_Active;
    }

    std::uint64_t Catalog::revision() const
    {
        return m_Revision.load();
    }

    void Catalog::prefer(std::string tag)
    {
        std::lock_guard lock(m_Mutex);
        if (tag != m_Preferred)
        {
            m_Preferred = std::move(tag);
            rebuild();
        }
    }

    decltype(Contribution::Keys) Catalog::defaults() const
    {
        std::lock_guard lock(m_Mutex);
        return m_Index.Keys;
    }

    bool Catalog::hasKey(const char* key) const
    {
        std::lock_guard lock(m_Mutex);
        return key && m_Index.Keys.contains(key);
    }

    bool Catalog::hasTranslation(const char* language, const char* key) const
    {
        if (!key)
            return false;
        const auto tag = Message::canonical(language);
        std::lock_guard lock(m_Mutex);
        return m_Index.Translations.contains({ tag, key });
    }

    std::string Catalog::text(const char* language, const char* key, std::span<const blackout::FormatArgument> args, bool& found) const
    {
        found = false;
        if (!key)
            return {};
        auto tag = Message::canonical(language);
        std::string pattern, base, locale;
        {
            std::lock_guard lock(m_Mutex);
            auto k = m_Index.Keys.find(key);
            if (k == m_Index.Keys.end())
                return key;
            found = true;
            base = k->second;
            locale = tag.empty() ? m_Active : tag;
            for (const auto& id : fallback(locale))
                if (auto it = m_Index.Translations.find({ id, key }); it != m_Index.Translations.end())
                {
                    pattern = it->second.Text;
                    locale = id;
                    break;
                }
        }
        if (pattern.empty())
        {
            pattern = base;
            locale = "en-US";
        }
        if (args.empty() && pattern.find('{') == pattern.npos)
            return pattern;
        if (auto text = Message::format(pattern, locale, args))
            return *text;
        if (pattern != base)
            if (auto text = Message::format(base, "en-US", args))
                return *text;
        return base;
    }

    std::string Catalog::resource(const char* language, const char* key, blackout::LocalizationDomain domain) const
    {
        if (!key)
            return {};
        auto tag = Message::canonical(language);
        std::lock_guard lock(m_Mutex);
        for (const auto& id : fallback(tag.empty() ? m_Active : tag))
            if (auto it = m_Index.Resources.find({ id, key, domain }); it != m_Index.Resources.end())
                return it->second.Text;
        return {};
    }
}
