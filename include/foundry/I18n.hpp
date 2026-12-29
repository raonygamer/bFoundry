#pragma once

#include <runner/package/Path.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace foundry
{
    /// What a language has: the runtime's and mods' own texts, the game's text, the game's speech.
    enum class TextDomain : std::uint32_t
    {
        Interface = 1, ///< Captions supplied by the runtime or mods.
        GameText = 2,  ///< String tables used by the title.
        Speech = 4     ///< Voice resources selected per mission.
    };

    /// Metadata used to select localized text and files.
    struct Language
    {
        /// Its tag, as "fr" or "en-US".
        std::string ID;
        std::string Name; ///< Display name shown in the language selector.
        /// The language its texts fall back to before its parent tag's, if any.
        std::string Fallback;
        /// TextDomain bits.
        std::uint32_t Domains = 0;
    };

    /// A borrowed message and its qualified catalog key.
    struct TextEntry
    {
        std::string_view Key;   ///< Owner and local name separated by a slash, such as `my-mod/greeting`.
        std::string_view Value; ///< UTF-8 message pattern or literal.
    };

    /// File associated with a key for one language and domain.
    struct TextResource
    {
        std::string_view Key; ///< Owner and local name separated by a slash, such as `my-mod/greeting`.
        /// A path its domain's user reads: one of the game's disc's, for its text and speech.
        runner::package::Path Path;
        TextDomain Kind; ///< Consumer that interprets the resource path.
    };

    /// Named substitution for a message pattern such as `{count}`.
    struct TextArgument
    {
        std::string_view Name; ///< Name used between braces in the pattern.
        /// Text or numeric value substituted into the message.
        std::variant<std::string_view, std::int64_t, double> Value;
    };

    /// Shares localized text and game resources between the runtime and mods. Each key includes the
    /// contributor ID, as in `my-mod/greeting`, and has an English default. Individual languages may
    /// supply translations and replacement game files.
    class I18n
    {
    public:
        /// Owns one contributor's entries until cleared or destroyed.
        ///
        /// @note Access is thread-safe. Destroy the source before its catalog.
        class Source
        {
        public:
            /// Withdraws the contributor's entries and releases its ID.
            virtual ~Source() = default;

            /// Registers or updates a language description.
            ///
            /// @param language Tag, display name, fallback and supported domains.
            /// @return False for an invalid tag, missing name, invalid or self fallback, unknown domain bits or
            ///         detached source.
            virtual bool AddLanguage(const Language& language) = 0;
            /// Registers a batch of English defaults.
            ///
            /// @param keys Qualified keys owned by this source and their nonempty English text, copied on
            ///        registration.
            /// @return False without changing entries if detached, a key lies outside the source namespace or a
            ///         value is empty.
            virtual bool Keys(std::span<const TextEntry> keys) = 0;
            /// Supplies translations, including overrides of other sources' keys.
            ///
            /// @param language Language tag to register or query.
            /// @param translations Key and message pairs copied during registration.
            /// @param priority Higher values win across sources. Equal priorities favor the lexically first
            ///        source ID.
            /// @return False for a detached source, invalid language or key or empty text.
            virtual bool Translations(std::string_view language, std::span<const TextEntry> translations, int priority) = 0;
            /// Registers paths to localized assets.
            ///
            /// @param language Language tag to register or query.
            /// @param resources Key, path and domain records copied during registration.
            /// @param priority Higher values win across sources. Equal priorities favor the lexically first
            ///        source ID.
            /// @return False for a detached source, invalid language, key or domain or empty path.
            virtual bool Resources(std::string_view language, std::span<const TextResource> resources, int priority) = 0;
            /// Imports a JSON file atomically. It may declare languages with `id`, `display_name`, `fallback` and
            /// `domains`, default keys, translations by language, resources with `language`, `key`, `domain` and
            /// `path`, and a shared priority.
            ///
            /// @param relative JSON file within the contributor's directory.
            /// @return False without partial additions if the owner, files, paths or data are invalid.
            virtual bool Asset(const std::filesystem::path& relative) = 0;
            /// Removes the contributed data while retaining the registration.
            virtual void Clear() = 0;
        };

        /// Ends catalog access after all sources have been released.
        virtual ~I18n() = default;

        /// Reserves a contributor ID and its asset root.
        ///
        /// @param id Unique source namespace, usually a mod ID.
        /// @param directory Package directory containing the source's assets.
        /// @return Owned source or null for an empty or duplicate ID.
        virtual std::unique_ptr<Source> Attach(std::string_view id, const runner::package::Path& directory) const = 0;

        /// Lists languages and the text and resource domains each can supply.
        ///
        /// @return A snapshot in tag order.
        virtual std::vector<Language> GetLanguages() const = 0;
        /// Changes the language preference, saving it when settings are connected.
        ///
        /// @param language Available language tag or `auto` for the system preference.
        /// @return False if the requested language is unavailable or the tag is invalid.
        virtual bool Select(std::string_view language) const = 0;
        /// Resolves the preference through the available fallbacks.
        ///
        /// @return The active language tag.
        virtual std::string GetSelected() const = 0;
        /// Checks the English defaults.
        ///
        /// @param key Qualified catalog key.
        /// @return True when the key has a registered base text.
        virtual bool HasKey(std::string_view key) const = 0;
        /// Checks one language without following fallbacks.
        ///
        /// @param language Language tag to register or query.
        /// @param key Qualified catalog key.
        /// @return True when a translation exists for the exact canonical tag and key.
        virtual bool HasTranslation(std::string_view language, std::string_view key) const = 0;
        /// Formats a localized message, falling back to English on a missing translation or invalid pattern.
        ///
        /// @param language Desired tag, empty for the active language.
        /// @param key Qualified catalog key.
        /// @param arguments Named values for pattern substitution.
        /// @return Formatted text, the English pattern if formatting fails, or the key itself if unknown.
        virtual std::string Text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments = {}) const = 0;
        /// Looks up a file through the language fallback chain.
        ///
        /// @param language Desired tag, empty for the active language.
        /// @param key Qualified catalog key.
        /// @param kind Resource domain to search.
        /// @return Path to the matching resource or an empty path if absent.
        virtual runner::package::Path Resource(std::string_view language, std::string_view key, TextDomain kind) const = 0;
        /// Translates a key or the longest matching whole English phrases.
        ///
        /// @param text Catalog key or English caption.
        /// @param caps Whether to uppercase translated text.
        /// @return Display text with unmatched bytes preserved.
        virtual std::string Caption(std::string_view text, bool caps) const = 0;
        /// Checks for changes to language selection or contributed data.
        ///
        /// @return Counter suitable for invalidating cached text.
        virtual std::uint64_t GetRevision() const noexcept = 0;
    };
}
