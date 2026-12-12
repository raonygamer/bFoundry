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
        Internationalization(bjit::guest::Machine& recompiler, const runner::Disc* disc, const std::filesystem::path& own);

        Catalog& catalog() noexcept
        {
            return m_Catalog;
        }

        GameText& gameText() noexcept
        {
            return m_Text;
        }

        const Captions& captions() const noexcept
        {
            return m_Captions;
        }

        const GameLanguage& gameLanguage() const noexcept
        {
            return m_Game;
        }

        void setLanguageSetting(LanguageSetting* setting) noexcept
        {
            m_Setting = setting;
        }

        std::unique_ptr<Source> attach(std::string_view id, const std::filesystem::path& directory) const override;
        std::vector<Language> languages() const override;
        bool select(std::string_view language) const override;
        std::string selected() const override;
        bool hasKey(std::string_view key) const override;
        bool hasTranslation(std::string_view language, std::string_view key) const override;
        std::string text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments) const override;
        std::string resource(std::string_view language, std::string_view key, TextDomain kind) const override;
        std::string caption(std::string_view text, bool caps) const override;
        std::uint64_t revision() const noexcept override;

    private:
        mutable Catalog m_Catalog;
        Catalog::Owner m_Owner = 0;
        GameText m_Text;
        Captions m_Captions;
        GameLanguage m_Game;
        LanguageSetting* m_Setting = nullptr;
        // Last, so that its hooks go first.
        hooks::OwnedHookGroup m_Hooks;
    };
}
