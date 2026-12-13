#pragma once

#include <foundry/Export.hpp>

#include <foundry/i18n/Message.hpp>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace foundry::i18n
{
    using Domain = TextDomain;
    using LanguageInfo = Language;

    // The texts of every language, as the runtime and mods give them: each key, named
    // "owner/name", has its English text, and each language its translations of the keys
    // and the files it has for the game, its resources. A text missing in a language falls
    // back through the language's fallback and parent tags to English. Thread-safe.
    class FOUNDRY_API Catalog
    {
    public:
        // Who gives texts: its keys are named after its ID. 0 is none.
        using Owner = std::uint64_t;

        using Text = TextEntry;
        using Resource = TextResource;

        // An owner for id, whose asset files are read from directory; 0 where id has one.
        Owner Attach(std::string id, std::filesystem::path directory);
        // Forgets owner and all it gave.
        void Detach(Owner owner);
        // Forgets what owner gave.
        void Clear(Owner owner);

        bool AddLanguage(Owner owner, const LanguageInfo& info);
        // The English texts of owner's keys, each named after it.
        bool Keys(Owner owner, std::span<const Text> keys);
        // Translations into language; where owners translate a key alike, the higher
        // priority's wins.
        bool Translations(Owner owner, std::string_view language, std::span<const Text> translations, int priority);
        bool Resources(Owner owner, std::string_view language, std::span<const Resource> resources, int priority);
        // Adds what a JSON file in owner's directory gives, all or nothing: its "languages"
        // ({"id", "display_name", "fallback", "domains"}), "keys", "translations" by
        // language, "resources" ({"language", "key", "domain", "path"}) and "priority".
        // keyNamespace names its keys' owner where it is not owner's ID.
        bool Asset(Owner owner, const std::filesystem::path& relative, std::string_view keyNamespace = {});

        std::vector<LanguageInfo> GetLanguages() const;
        // The language the texts are shown in: the one preferred, or the nearest the
        // catalog has, or English.
        std::string GetActive() const;
        void Prefer(std::string tag);
        // Every key, with its English text.
        std::map<std::string, std::string, std::less<>> GetDefaults() const;
        bool HasKey(std::string_view key) const;
        bool HasTranslation(std::string_view language, std::string_view key) const;
        // key's text in language, or the active language where it is empty, formatted with
        // arguments; key itself where there is no such key, found then false.
        std::string GetText(std::string_view language, std::string_view key, std::span<const MessageArgument> arguments, bool& found) const;

        std::string GetText(std::string_view key) const
        {
            bool found = false;
            return GetText({}, key, {}, found);
        }

        // The path of key's resource of kind in language, or the active language; empty
        // where it has none.
        std::string GetResourcePath(std::string_view language, std::string_view key, Domain kind) const;

        // Changes as anything the texts depend on changes.
        std::uint64_t GetRevision() const noexcept
        {
            return revision.load(std::memory_order_acquire);
        }

    private:
        struct Value
        {
            std::string Text;
            int Priority = 0;
        };

        struct Contribution
        {
            std::map<std::string, LanguageInfo, std::less<>> Languages;
            std::map<std::string, std::string, std::less<>> Keys;
            std::map<std::pair<std::string, std::string>, Value, std::less<>> Translations;
            std::map<std::tuple<std::string, std::string, Domain>, Value, std::less<>> Resources;
        };

        struct Source
        {
            std::string ID;
            std::filesystem::path Directory;
            Contribution Data;
        };

        void Rebuild();
        std::vector<std::string> Fallback(const std::string& tag) const;

        mutable std::mutex mutex;
        std::map<Owner, Source> sources;
        Contribution index;
        std::string preferred = "en-US";
        std::string active = "en-US";
        Owner next = 0;
        std::atomic<std::uint64_t> revision = 0;
    };
}
