#pragma once

#include <blackout/Export.hpp>

#include <blackout/Features.hpp>
#include <blackout/fixes/GameFixes.hpp>
#include <blackout/i18n/Internationalization.hpp>
#include <blackout/mods/GameplayWatch.hpp>
#include <blackout/mods/Manifest.hpp>
#include <blackout/mods/ModImports.hpp>
#include <blackout/mods/ModManager.hpp>
#include <blackout/symbols/SymbolRegistry.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/TitleMenu.hpp>
#include <blackout/ui/mods/ModBrowser.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>
#include <blackout/ui/options/OptionsMenu.hpp>

#include <brunner/RunnerContext.hpp>

#include <filesystem>

namespace blackout
{
    // The runtime, as bRunner starts it: it names what it knows of the game, fixes what
    // BLACK assumed of the console, adds its features and their options to the game's
    // options menus and QUIT to its title menu, then loads the mods. Made before the
    // title runs and destroyed once it has stopped, when the mods stop first and the
    // features' and fixes' hooks go after.
    class BLACKOUT_API Runtime
    {
    public:
        // manifest is the runtime's own; mods is the mods folder.
        // own is the runtime's package.
        Runtime(brunner::RunnerContext& runner, const std::filesystem::path& mods, const std::filesystem::path& own, mods::Manifest manifest);

        // Whether the game's clock follows the time frames take.
        bool frameTime() const noexcept
        {
            return m_Fixes.frameTime();
        }

        // The runtime's parts, for mods to work with.
        symbols::SymbolRegistry& symbols() noexcept
        {
            return m_Symbols;
        }

        fixes::GameFixes& fixes() noexcept
        {
            return m_Fixes;
        }

        ui::FrontEndUpdate& frontEnd() noexcept
        {
            return m_FrontEnd;
        }

        i18n::Internationalization& texts() noexcept
        {
            return m_Texts;
        }

        ui::options::OptionCatalog& options() noexcept
        {
            return m_Options;
        }

        Features& features() noexcept
        {
            return m_Features;
        }

        ui::options::OptionsMenu& optionsMenu() noexcept
        {
            return m_OptionsMenu;
        }

        ui::TitleMenu& titleMenu() noexcept
        {
            return m_TitleMenu;
        }

        mods::ModManager& mods() noexcept
        {
            return m_Mods;
        }

    private:
        symbols::SymbolRegistry m_Symbols;
        // The runtime's own names in it.
        symbols::OwnedSymbols m_OwnSymbols = { m_Symbols, this };
        fixes::GameFixes m_Fixes;
        // Before what it runs, which it outlives.
        ui::FrontEndUpdate m_FrontEnd;
        // Before what shows text, which it outlives.
        i18n::Internationalization m_Texts;
        // The pages the features add to the options menu, which outlive it.
        ui::options::OptionCatalog m_Options;
        Features m_Features;
        ui::options::OptionsMenu m_OptionsMenu;
        ui::TitleMenu m_TitleMenu;
        mods::ModManager m_Mods;
        // After the mods, which it starts and stops as the game enters and leaves gameplay.
        mods::GameplayWatch m_Gameplay;
        mods::ModImports m_Imports;
        ui::mods::ModBrowser m_Browser;
    };

    // The runtime, from before the mods start until it stops: what mods reach its parts
    // through.
    BLACKOUT_API Runtime& runtime() noexcept;
}
