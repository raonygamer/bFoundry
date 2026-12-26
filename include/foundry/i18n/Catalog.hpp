#pragma once

#include <runner/package/Path.hpp>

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
    /// Category separating interface, string table and speech resources.
    using Domain = TextDomain;
    /// Canonical language record exchanged with mod sources.
    using LanguageInfo = Language;

    /// The texts of every language, as the runtime and mods give them: each key, named "owner/name", has its
    /// English text, and each language its translations of the keys and the files it has for the game, its
    /// resources. A text missing in a language falls back through the language's fallback and parent tags to
    /// English. Thread-safe.
    class FOUNDRY_API Catalog
    {
    public:
        /// Who gives texts: its keys are named after its ID. 0 is none.
        using Owner = std::uint64_t;

        /// Default or translated catalog entry supplied by a contributor.
        using Text = TextEntry;
        /// Localized file entry supplied by a contributor.
        using Resource = TextResource;

        /// Reserves a source ID and directory.
        ///
        /// @param id Unique source namespace, usually a mod ID.
        /// @param directory Package directory containing the source's assets.
        /// @return A new owner token or zero for an empty or duplicate ID.
        Owner Attach(std::string id, runner::package::Path directory);
        /// Removes the source and all its data. Unknown tokens are ignored.
        ///
        /// @param owner Registration returned by Attach.
        void Detach(Owner owner);
        /// Removes the contributed data while retaining the registration.
        ///
        /// @param owner Registration returned by Attach.
        void Clear(Owner owner);

        /// Registers or updates a language description.
        ///
        /// @param owner Registration returned by Attach.
        /// @param info Tag, display name, fallback and supported domains.
        /// @return False for an invalid tag, missing name, invalid or self fallback, unknown domain bits or
        ///         detached source.
        bool AddLanguage(Owner owner, const LanguageInfo& info);
        /// Registers a batch of English defaults.
        ///
        /// @param owner Registration returned by Attach.
        /// @param keys Qualified keys owned by this source and their nonempty English text, copied on
        ///        registration.
        /// @return False without changing entries if detached, a key lies outside the source namespace or a value
        ///         is empty.
        bool Keys(Owner owner, std::span<const Text> keys);
        /// Supplies translations, including overrides of other sources' keys.
        ///
        /// @param owner Registration returned by Attach.
        /// @param language Language tag to register or query.
        /// @param translations Key and message pairs copied during registration.
        /// @param priority Higher values win across sources. Equal priorities favor the lexically first source
        ///        ID.
        /// @return False for a detached source, invalid language or key or empty text.
        bool Translations(Owner owner, std::string_view language, std::span<const Text> translations, int priority);
        /// Registers paths to localized assets.
        ///
        /// @param owner Registration returned by Attach.
        /// @param language Language tag to register or query.
        /// @param resources Key, path and domain records copied during registration.
        /// @param priority Higher values win across sources. Equal priorities favor the lexically first source
        ///        ID.
        /// @return False for a detached source, invalid language, key or domain or empty path.
        bool Resources(Owner owner, std::string_view language, std::span<const Resource> resources, int priority);
        /// Imports a JSON file atomically. It may declare languages with `id`, `display_name`, `fallback` and
        /// `domains`, default keys, translations by language, resources with `language`, `key`, `domain` and
        /// `path`, and a shared priority.
        ///
        /// @param owner Registration returned by Attach.
        /// @param relative JSON file within the contributor's directory.
        /// @param keyNamespace Optional alternative owner prefix for keys in this file.
        /// @return False without partial additions if the owner, files, paths or data are invalid.
        bool Asset(Owner owner, const std::filesystem::path& relative, std::string_view keyNamespace = {});

        /// Collects the merged languages and their available domains.
        ///
        /// @return Snapshot in tag order.
        std::vector<LanguageInfo> GetLanguages() const;
        /// Looks up the nearest supported language.
        ///
        /// @return Resolved tag or US English when no match exists.
        std::string GetActive() const;
        /// Updates the requested language even when only a fallback is available.
        ///
        /// @param tag Canonical tag at which to begin fallback.
        void Prefer(std::string tag);
        /// Copies the English message index.
        ///
        /// @return Default pattern for every registered key.
        std::map<std::string, std::string, std::less<>> GetDefaults() const;
        /// Checks the default text index.
        ///
        /// @param key Qualified catalog key.
        /// @return True if an English pattern exists.
        bool HasKey(std::string_view key) const;
        /// Checks a language directly without falling back.
        ///
        /// @param language Language tag to register or query.
        /// @param key Qualified catalog key.
        /// @return True for an exact canonical tag and key match.
        bool HasTranslation(std::string_view language, std::string_view key) const;
        /// Resolves and formats the pattern, retrying in English on formatting failure.
        ///
        /// @param language Desired tag, empty for the active language.
        /// @param key Qualified catalog key.
        /// @param arguments Named values for pattern substitution.
        /// @param found Set to true exactly when an English default exists.
        /// @return Localized message, unformatted default if both formats fail or the input key when unknown.
        std::string GetText(std::string_view language, std::string_view key, std::span<const MessageArgument> arguments, bool& found) const;

        /// Looks up an argument-free message.
        ///
        /// @param key Qualified catalog key.
        /// @return Active text, its English fallback or the key itself if unknown.
        std::string GetText(std::string_view key) const
        {
            bool found = false;
            return GetText({}, key, {}, found);
        }

        /// Resolves a resource independently of the message defaults.
        ///
        /// @param language Desired tag, empty for the active language.
        /// @param key Qualified catalog key.
        /// @param kind Resource domain to search.
        /// @return First matching path in fallback order, empty when none exists.
        runner::package::Path GetResourcePath(std::string_view language, std::string_view key, Domain kind) const;

        /// Checks the merged catalog's generation.
        ///
        /// @return Counter incremented after every rebuild.
        std::uint64_t GetRevision() const noexcept
        {
            return revision.load(std::memory_order_acquire);
        }

    private:
        /// File reference retained as long as its source contributes to the catalog.
        struct ResourceValue
        {
            runner::package::Path File; ///< Disc name or mounted resource.
            int Priority = 0;           ///< Higher priorities override lower ones.
        };

        /// Text ranked against contributions from other sources.
        struct Value
        {
            std::string Text; ///< Message pattern or resource path.
            int Priority = 0; ///< Higher values win when the catalog merges matching entries.
        };

        /// Data attributed to one owner or combined for lookup.
        struct Contribution
        {
            std::map<std::string, LanguageInfo, std::less<>> Languages; ///< Language metadata by canonical tag.
            std::map<std::string, std::string, std::less<>> Keys;       ///< English patterns by qualified key.
            /// Ranked patterns by tag and key.
            std::map<std::pair<std::string, std::string>, Value, std::less<>> Translations;
            /// Ranked paths by tag, key and domain.
            std::map<std::tuple<std::string, std::string, Domain>, ResourceValue, std::less<>> Resources;
        };

        /// Registered package and its independently removable entries.
        struct Source
        {
            std::string ID;                  ///< Namespace used for default keys and priority tie breaking.
            runner::package::Path Directory; ///< Root within which asset files must resolve.
            Contribution Data;               ///< Current contributions from this owner.
        };

        /// Merges sources in ID order, resolves the preferred language and publishes a new revision.
        ///
        /// @note Caller holds the catalog mutex.
        void Rebuild();
        /// Visits explicit fallbacks before less specific parent tags, then adds English.
        ///
        /// @note Caller holds the catalog mutex.
        /// @param tag Initial language tag.
        /// @return Ordered, cycle-free list of candidates.
        std::vector<std::string> Fallback(const std::string& tag) const;

        mutable std::mutex mutex;                ///< Guards the source registry, merged index and language choice.
        std::map<Owner, Source> sources;         ///< Independent contributions by registration token.
        Contribution index;                      ///< Merged view used by all lookups.
        std::string preferred = "en-US";         ///< Requested tag before fallback.
        std::string active = "en-US";            ///< Best available tag for the current preference.
        Owner next = 0;                          ///< Last issued owner token, with zero reserved.
        std::atomic<std::uint64_t> revision = 0; ///< Published generation used by readers to refresh caches.
    };
}
