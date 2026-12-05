#pragma once

#include <blackout/Export.hpp>

#include <blackout/i18n/Message.hpp>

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

namespace blackout::i18n
{
    using Domain = TextDomain;
    using LanguageInfo = Language;

    // The texts of every language, as the runtime and mods give them: each key, named
    // "owner/name", has its English text, and each language its translations of the keys
    // and the files it has for the game, its resources. A text missing in a language falls
    // back through the language's fallback and parent tags to English. Thread-safe.
    class BLACKOUT_API Catalog
    {
    public:
        // Who gives texts: its keys are named after its ID. 0 is none.
        using Owner = std::uint64_t;

        using Text = TextEntry;
        using Resource = TextResource;

        // An owner for id, whose asset files are read from directory; 0 where id has one.
        Owner attach(std::string id, std::filesystem::path directory);
        // Forgets owner and all it gave.
        void detach(Owner owner);
        // Forgets what owner gave.
        void clear(Owner owner);

        bool language(Owner owner, const LanguageInfo& info);
        // The English texts of owner's keys, each named after it.
        bool keys(Owner owner, std::span<const Text> keys);
        // Translations into language; where owners translate a key alike, the higher
        // priority's wins.
        bool translations(Owner owner, std::string_view language, std::span<const Text> translations, int priority);
        bool resources(Owner owner, std::string_view language, std::span<const Resource> resources, int priority);
        // Adds what a JSON file in owner's directory gives, all or nothing: its "languages"
        // ({"id", "display_name", "fallback", "domains"}), "keys", "translations" by
        // language, "resources" ({"language", "key", "domain", "path"}) and "priority".
        // keyNamespace names its keys' owner where it is not owner's ID.
        bool asset(Owner owner, const std::filesystem::path& relative, std::string_view keyNamespace = {});

        std::vector<LanguageInfo> languages() const;
        // The language the texts are shown in: the one preferred, or the nearest the
        // catalog has, or English.
        std::string active() const;
        void prefer(std::string tag);
        // Every key, with its English text.
        std::map<std::string, std::string, std::less<>> defaults() const;
        bool hasKey(std::string_view key) const;
        bool hasTranslation(std::string_view language, std::string_view key) const;
        // key's text in language, or the active language where it is empty, formatted with
        // arguments; key itself where there is no such key, found then false.
        std::string text(std::string_view language, std::string_view key, std::span<const MessageArgument> arguments, bool& found) const;

        std::string text(std::string_view key) const
        {
            bool found = false;
            return text({}, key, {}, found);
        }

        // The path of key's resource of kind in language, or the active language; empty
        // where it has none.
        std::string resource(std::string_view language, std::string_view key, Domain kind) const;

        // Changes as anything the texts depend on changes.
        std::uint64_t revision() const noexcept
        {
            return m_Revision.load(std::memory_order_acquire);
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

        void rebuild();
        std::vector<std::string> fallback(const std::string& tag) const;

        mutable std::mutex m_Mutex;
        std::map<Owner, Source> m_Sources;
        Contribution m_Index;
        std::string m_Preferred = "en-US";
        std::string m_Active = "en-US";
        Owner m_Next = 0;
        std::atomic<std::uint64_t> m_Revision = 0;
    };
}
