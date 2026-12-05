#pragma once

#include "Features.hpp"
#include "fixes/GameFixes.hpp"
#include "i18n/Internationalization.hpp"
#include "mods/Manifest.hpp"
#include "mods/ModManager.hpp"
#include "symbols/SymbolRegistry.hpp"
#include "ui/FrontEndUpdate.hpp"
#include "ui/TitleMenu.hpp"
#include "ui/options/OptionCatalog.hpp"
#include "ui/options/OptionsMenu.hpp"

#include <brunner/RunnerContext.hpp>

#include <filesystem>

namespace blackout
{
    // The runtime, as bRunner starts it: it names what it knows of the game, fixes what
    // BLACK assumed of the console, adds its features and their options to the game's
    // options menus and QUIT to its title menu, then loads the mods. Made before the
    // title runs and destroyed once it has stopped, when the mods stop first and the
    // features' and fixes' hooks go after.
    class Runtime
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
    };
}
