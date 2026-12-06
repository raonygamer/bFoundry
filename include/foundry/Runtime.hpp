#pragma once

#include <foundry/Export.hpp>

#include <foundry/Features.hpp>
#include <foundry/GSymbolTable.hpp>
#include <foundry/fixes/GameFixes.hpp>
#include <foundry/i18n/Internationalization.hpp>
#include <foundry/mods/GameplayWatch.hpp>
#include <foundry/mods/Manifest.hpp>
#include <foundry/mods/ModImports.hpp>
#include <foundry/mods/ModManager.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/PageScenes.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/menus/ConfirmWarningScene.hpp>
#include <foundry/ui/mods/ModBrowser.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/options/OptionsMenu.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <runner/Context.hpp>

#include <filesystem>

namespace foundry
{
    // The runtime, as bRunner starts it: it names what it knows of the game, fixes what
    // BLACK assumed of the console, adds its features and their options to the game's
    // options menus and QUIT to its title menu, then loads the mods. Made before the
    // title runs and destroyed once it has stopped, when the mods stop first and the
    // features' and fixes' hooks go after.
    class FOUNDRY_API Runtime
    {
    public:
        // manifest is the runtime's own; mods is the mods folder.
        // own is the runtime's package.
        Runtime(runner::Context& runner, const std::filesystem::path& mods, const std::filesystem::path& own, mods::Manifest manifest);

        // Whether the game's clock follows the time frames take.
        bool frameTime() const noexcept
        {
            return m_Fixes.frameTime();
        }

        // The runtime's parts, for mods to work with.
        GSymbolTable& symbols() noexcept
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

        ui::FrameEnd& frameEnd() noexcept
        {
            return m_FrameEnd;
        }

        // The scene stack, which the runtime's and the mods' native screens go on.
        ui::scene::SceneManager& scenes() noexcept
        {
            return m_Scenes;
        }

        // What the front end's pages' scripts do to the game, for scenes that stand in for
        // them.
        ui::PageScripts& pageScripts() noexcept
        {
            return m_PageScripts;
        }

        // Scenes shown in place of the front end's pages.
        ui::PageScenes& pageScenes() noexcept
        {
            return m_PageScenes;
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

        mods::ModManager& mods() noexcept
        {
            return m_Mods;
        }

    private:
        // Before anything that calls or hooks the game.
        GSymbolTable m_Symbols;
        fixes::GameFixes m_Fixes;
        // Before what it runs, which it outlives.
        ui::FrontEndUpdate m_FrontEnd;
        ui::FrameEnd m_FrameEnd;
        // Before what shows text, which it outlives.
        i18n::Internationalization m_Texts;
        // The pages the features add to the options menu, which outlive it.
        ui::options::OptionCatalog m_Options;
        Features m_Features;
        // What the menu scenes last asked of ConfirmWarning, which outlives them.
        ui::menus::Confirmation m_Confirmation;
        // After the features, whose canvas and input it uses, and before the mods, whose
        // scenes it may hold until it is destroyed after them.
        ui::scene::SceneManager m_Scenes;
        ui::PageScripts m_PageScripts;
        ui::PageScenes m_PageScenes;
        ui::options::OptionsMenu m_OptionsMenu;
        mods::ModManager m_Mods;
        // After the mods, which it starts and stops as the game enters and leaves gameplay.
        mods::GameplayWatch m_Gameplay;
        mods::ModImports m_Imports;
        ui::mods::ModBrowser m_Browser;
    };

    // The runtime, from before the mods start until it stops: what mods reach its parts
    // through.
    FOUNDRY_API Runtime& runtime() noexcept;
}
