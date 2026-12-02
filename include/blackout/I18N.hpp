#pragma once
#include <blackout/ModAPI.hpp>
#include <span>
#include <string>

namespace blackout
{
    using LocalizationOwner = std::uint64_t;
    enum class LocalizationDomain : std::uint32_t
    {
        Interface = 1,
        GameText = 2,
        Speech = 4
    };

    struct Language
    {
        const char *ID, *DisplayName, *Fallback;
        std::uint32_t Domains;
    };

    struct TextKey
    {
        const char *ID, *Default;
    };

    struct Translation
    {
        const char *Key, *Pattern;
    };

    struct LanguageResource
    {
        const char *Key, *Path;
        LocalizationDomain Domain;
    };
    enum class ArgumentType : std::uint32_t
    {
        Text,
        Integer,
        Decimal
    };

    struct FormatArgument
    {
        const char* Name;
        ArgumentType Type;

        union
        {
            const char* Text;
            std::int64_t Integer;
            double Decimal;
        };
    };

    struct I18N
    {
        using VisitLanguage = void (*)(void*, const Language&);
        using WriteText = void (*)(void*, const char*, std::size_t);
        LocalizationOwner (*Connect)(const ModAPI*);
        bool (*LanguageRecord)(LocalizationOwner, const Language&);
        bool (*Keys)(LocalizationOwner, const TextKey*, std::size_t);
        bool (*Translations)(LocalizationOwner, const char*, const Translation*, std::size_t, int);
        bool (*Resources)(LocalizationOwner, const char*, const LanguageResource*, std::size_t, int);
        bool (*Asset)(LocalizationOwner, const char*);
        void (*Clear)(LocalizationOwner);
        void (*Languages)(void*, VisitLanguage);
        bool (*Select)(const char*);
        void (*Selected)(void*, WriteText);
        bool (*HasKey)(const char*);
        bool (*HasTranslation)(const char*, const char*);
        bool (*Resolve)(const char*, const char*, const FormatArgument*, std::size_t, void*, WriteText);
        bool (*Resource)(const char*, const char*, LocalizationDomain, void*, WriteText);

        LocalizationOwner connect(const ModAPI& api) const
        {
            return Connect(&api);
        }

        bool registerLanguage(LocalizationOwner owner, const Language& language) const
        {
            return LanguageRecord(owner, language);
        }

        bool registerKeys(LocalizationOwner owner, std::span<const TextKey> keys) const
        {
            return Keys(owner, keys.data(), keys.size());
        }

        bool registerKey(LocalizationOwner owner, const TextKey& key) const
        {
            return registerKeys(owner, { &key, 1 });
        }

        bool registerTranslations(LocalizationOwner owner, const char* language, std::span<const Translation> entries, int priority = 0) const
        {
            return Translations(owner, language, entries.data(), entries.size(), priority);
        }

        bool registerResources(LocalizationOwner owner, const char* language, std::span<const LanguageResource> resources, int priority = 0) const
        {
            return Resources(owner, language, resources.data(), resources.size(), priority);
        }

        bool registerAsset(LocalizationOwner owner, const char* relativePath) const
        {
            return Asset(owner, relativePath);
        }

        void clear(LocalizationOwner owner) const
        {
            Clear(owner);
        }

        void languages(void* context, VisitLanguage visit) const
        {
            Languages(context, visit);
        }

        bool select(const char* language) const
        {
            return Select(language);
        }

        std::string selected() const
        {
            std::string out;
            Selected(&out, copy);
            return out;
        }

        bool hasKey(const char* key) const
        {
            return HasKey(key);
        }

        bool hasTranslation(const char* language, const char* key) const
        {
            return HasTranslation(language, key);
        }

        std::string text(const char* key, const char* language = nullptr, std::span<const FormatArgument> args = {}) const
        {
            std::string out;
            Resolve(language, key, args.data(), args.size(), &out, copy);
            return out;
        }

        std::string resource(const char* key, LocalizationDomain domain, const char* language = nullptr) const
        {
            std::string out;
            Resource(language, key, domain, &out, copy);
            return out;
        }

    private:
        static void copy(void* context, const char* text, std::size_t size)
        {
            static_cast<std::string*>(context)->assign(text, size);
        }
    };

    inline constexpr char I18NService[] = "blackout-i18n.localization.1";

    struct LanguageObserver
    {
        void (*Changed)(const char* language);

        void changed(const char* language) const
        {
            Changed(language);
        }

        static constexpr char Prefix[] = "blackout-i18n.observer.";

        bool publish(const ModAPI& api) const
        {
            return api.publishService((std::string(Prefix) + api.ID).c_str(), this);
        }
    };
}
