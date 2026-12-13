#pragma once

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

    // The texts in the player's language: the runtime's own, from its translations, and the
    // game's, its strings and speech, with the I18n service through which mods give and read
    // theirs. Made before the title runs, with the game's string lookup and language hooked
    // where the game's code is as they expect; the language setting, which the features
    // make, is handed to it before mods start.
    class FOUNDRY_API Internationalization final : public I18n
    {
    public:
        // own is the runtime's package, which has its translations.
        Internationalization(bjit::guest::Machine& machine, const runner::Disc* disc, const std::filesystem::path& own);

        Catalog& GetCatalog() noexcept
        {
            return catalog;
        }

        GameText& GetGameText() noexcept
        {
            return text;
        }

        const Captions& GetCaptions() const noexcept
        {
            return captions;
        }

        const GameLanguage& GetGameLanguage() const noexcept
        {
            return game;
        }

        void SetLanguageSetting(LanguageSetting* languageSetting) noexcept
        {
            setting = languageSetting;
        }

        std::unique_ptr<Source> Attach(std::string_view id, const std::filesystem::path& directory) const override;
        std::vector<Language> GetLanguages() const override;
        bool Select(std::string_view language) const override;
        std::string GetSelected() const override;
        bool HasKey(std::string_view key) const override;
        bool HasTranslation(std::string_view language, std::string_view key) const override;
        std::string Text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments) const override;
        std::string Resource(std::string_view language, std::string_view key, TextDomain kind) const override;
        std::string Caption(std::string_view source, bool caps) const override;
        std::uint64_t GetRevision() const noexcept override;

    private:
        mutable Catalog catalog;
        Catalog::Owner owner = 0;
        GameText text;
        Captions captions;
        GameLanguage game;
        LanguageSetting* setting = nullptr;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup hooks;
    };
}
