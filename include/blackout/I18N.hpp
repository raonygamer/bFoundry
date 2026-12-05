#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// Texts in the player's language, as the runtime and mods give them: each key, named after
// its giver's ID as "my-mod/greeting", has its English text, and each language its
// translations of the keys, and the files it has for the game.
namespace blackout
{
    // The I18N service's name, in ServiceRegistry.
    inline constexpr std::string_view I18NService = "blackout.i18n.1";

    // What a language has: the runtime's and mods' own texts, the game's text, the game's
    // speech.
    enum class TextDomain : std::uint32_t
    {
        Interface = 1,
        GameText = 2,
        Speech = 4
    };

    struct Language
    {
        // Its tag, as "fr" or "en-US".
        std::string ID;
        std::string Name;
        // The language its texts fall back to before its parent tag's, if any.
        std::string Fallback;
        // TextDomain bits.
        std::uint32_t Domains = 0;
    };

    struct TextEntry
    {
        std::string_view Key;
        std::string_view Value;
    };

    struct TextResource
    {
        std::string_view Key;
        // A path its domain's user reads: one of the game's disc's, for its text and speech.
        std::string_view Path;
        TextDomain Kind;
    };

    // A value a text's pattern names, as "{count}".
    struct TextArgument
    {
        std::string_view Name;
        std::variant<std::string_view, std::int64_t, double> Value;
    };

    class I18N
    {
    public:
        // What one giver gives, kept until it is destroyed. Thread-safe.
        class Source
        {
        public:
            virtual ~Source() = default;

            virtual bool language(const Language& language) = 0;
            // The English texts of keys named after the giver.
            virtual bool keys(std::span<const TextEntry> keys) = 0;
            // Where givers translate a key alike, the higher priority's wins.
            virtual bool translations(std::string_view language, std::span<const TextEntry> translations, int priority) = 0;
            virtual bool resources(std::string_view language, std::span<const TextResource> resources, int priority) = 0;
            // Adds what a JSON file in the giver's directory gives, all or nothing: its
            // "languages" ({"id", "display_name", "fallback", "domains"}), "keys",
            // "translations" by language, "resources" ({"language", "key", "domain",
            // "path"}) and "priority".
            virtual bool asset(const std::filesystem::path& relative) = 0;
            // Forgets what it gave.
            virtual void clear() = 0;
        };

        virtual ~I18N() = default;

        // A giver named id, as a mod's ID, whose files are in directory; none where id gives
        // already.
        virtual std::unique_ptr<Source> attach(std::string_view id, const std::filesystem::path& directory) const = 0;

        // The languages there are, with what each has.
        virtual std::vector<Language> languages() const = 0;
        // The language the player chose, as the options do: a tag, or "auto" for the
        // system's. False where there is no such language.
        virtual bool select(std::string_view language) const = 0;
        // The language the texts are shown in.
        virtual std::string selected() const = 0;
        virtual bool hasKey(std::string_view key) const = 0;
        virtual bool hasTranslation(std::string_view language, std::string_view key) const = 0;
        // key's text in language, or the one shown where it is empty, with arguments in it;
        // key itself where there is no such key.
        virtual std::string text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments = {}) const = 0;
        // The path of key's resource of kind in language, or the one shown; empty where none.
        virtual std::string resource(std::string_view language, std::string_view key, TextDomain kind) const = 0;
        // text as the runtime shows it: a key's text, or English text with the phrases the
        // texts translate in their place; in capitals where caps is set.
        virtual std::string caption(std::string_view text, bool caps) const = 0;
        // Changes whenever the texts shown change, as when the player chooses a language.
        virtual std::uint64_t revision() const noexcept = 0;
    };
}
