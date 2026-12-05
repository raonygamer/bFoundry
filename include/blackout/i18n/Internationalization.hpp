#pragma once

#include <blackout/Export.hpp>

#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/i18n/Captions.hpp>
#include <blackout/i18n/Catalog.hpp>
#include <blackout/i18n/GameLanguage.hpp>
#include <blackout/i18n/GameText.hpp>

#include <blackout/GSymbol.hpp>
#include <blackout/I18N.hpp>

#include <filesystem>

namespace brunner
{
    class Disc;
}

namespace blackout::i18n
{
    class LanguageSetting;

    // The texts in the player's language: the runtime's own, from its translations, and the
    // game's, its strings and speech, with the I18N service through which mods give and read
    // theirs. Made before the title runs, with the game's string lookup and language hooked
    // where the game's code is as they expect; the language setting, which the features
    // make, is handed to it before mods start.
    class BLACKOUT_API Internationalization final : public I18N
    {
    public:
        // own is the runtime's package, which has its translations.
        Internationalization(bjit::Recompiler& recompiler, const GSymbolTable& symbols, const brunner::Disc* disc, const std::filesystem::path& own);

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
