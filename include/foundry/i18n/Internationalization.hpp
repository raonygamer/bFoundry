#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/i18n/Captions.hpp>
#include <foundry/i18n/Catalog.hpp>
#include <foundry/i18n/GameLanguage.hpp>
#include <foundry/i18n/GameText.hpp>

#include <foundry/I18n.hpp>

#include <filesystem>

namespace runner
{
    class Disc;
}

namespace foundry::i18n
{
    class LanguageSetting;

    /// The texts in the player's language: the runtime's own, from its translations, and the game's, its strings
    /// and speech, with the I18n service through which mods give and read theirs. Made before the title runs,
    /// with the game's string lookup and language hooked where the game's code is as they expect; the language
    /// setting, which the features make, is handed to it before mods start.
    class FOUNDRY_API Internationalization final : public I18n
    {
    public:
        /// Loads runtime assets and installs supported game string and speech hooks before title startup.
        ///
        /// @param machine Machine used for hook registration.
        /// @param disc Optional disc for language discovery.
        /// @param own Runtime package root containing the translation assets.
        Internationalization(bjit::guest::Machine& machine, const runner::Disc* disc, const runner::package::Path& own);

        /// Gives runtime features access to the translation data.
        ///
        /// @return The service's shared catalog.
        Catalog& GetCatalog() noexcept
        {
            return catalog;
        }

        /// Provides title string bindings.
        ///
        /// @return The owned lookup replacement service.
        GameText& GetGameText() noexcept
        {
            return text;
        }

        /// Provides translated captions.
        ///
        /// @return The renderer backed by this catalog.
        const Captions& GetCaptions() const noexcept
        {
            return captions;
        }

        /// Exposes the startup language decision.
        ///
        /// @return The service tracking disc language and speech.
        const GameLanguage& GetGameLanguage() const noexcept
        {
            return game;
        }

        /// Connects persistent language selection before mods start.
        ///
        /// @param languageSetting Borrowed setting or null to change only the catalog preference.
        void SetLanguageSetting(LanguageSetting* languageSetting) noexcept
        {
            setting = languageSetting;
        }

        /// Reserves a contributor ID and its asset root.
        ///
        /// @param id Unique source namespace, usually a mod ID.
        /// @param directory Package directory containing the source's assets.
        /// @return Owned source or null for an empty or duplicate ID.
        std::unique_ptr<Source> Attach(std::string_view id, const runner::package::Path& directory) const override;
        /// Lists languages and the text and resource domains each can supply.
        ///
        /// @return A snapshot in tag order.
        std::vector<Language> GetLanguages() const override;
        /// Changes the language preference, saving it when settings are connected.
        ///
        /// @param language Available language tag or `auto` for the system preference.
        /// @return False if the requested language is unavailable or the tag is invalid.
        bool Select(std::string_view language) const override;
        /// Resolves the preference through the available fallbacks.
        ///
        /// @return The active language tag.
        std::string GetSelected() const override;
        /// Checks the English defaults.
        ///
        /// @param key Qualified catalog key.
        /// @return True when the key has a registered base text.
        bool HasKey(std::string_view key) const override;
        /// Checks one language without following fallbacks.
        ///
        /// @param language Language tag to register or query.
        /// @param key Qualified catalog key.
        /// @return True when a translation exists for the exact canonical tag and key.
        bool HasTranslation(std::string_view language, std::string_view key) const override;
        /// Formats a localized message, falling back to English on a missing translation or invalid pattern.
        ///
        /// @param language Desired tag, empty for the active language.
        /// @param key Qualified catalog key.
        /// @param arguments Named values for pattern substitution.
        /// @return Formatted text, the English pattern if formatting fails, or the key itself if unknown.
        std::string Text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments) const override;
        /// Looks up a file through the language fallback chain.
        ///
        /// @param language Desired tag, empty for the active language.
        /// @param key Qualified catalog key.
        /// @param kind Resource domain to search.
        /// @return Path to the matching resource or an empty string if absent.
        runner::package::Path Resource(std::string_view language, std::string_view key, TextDomain kind) const override;
        /// Translates a key or the longest matching whole English phrases.
        ///
        /// @param source Catalog key or English caption.
        /// @param caps Whether to uppercase translated text.
        /// @return Display text with unmatched bytes preserved.
        std::string Caption(std::string_view source, bool caps) const override;
        /// Checks for changes to language selection or contributed data.
        ///
        /// @return Counter suitable for invalidating cached text.
        std::uint64_t GetRevision() const noexcept override;

    private:
        mutable Catalog catalog;            ///< Registry shared by runtime, game and mod sources.
        Catalog::Owner owner = 0;           ///< Registration for all built-in assets and disc resources.
        GameText text;                      ///< Overrides game string IDs with catalog entries.
        Captions captions;                  ///< Translates keys and English phrases for UI callers.
        GameLanguage game;                  ///< Selects the retail string and speech files.
        LanguageSetting* setting = nullptr; ///< Optional runtime preference supplied before loading mods.
        /// Last, so that its hooks go first.
        hooks::OwnedHookGroup hooks;
    };
}
