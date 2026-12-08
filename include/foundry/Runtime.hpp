#pragma once

#include <foundry/Export.hpp>

#include <foundry/Features.hpp>
#include <foundry/GSymbolTable.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/fixes/GameFixes.hpp>
#include <foundry/i18n/Internationalization.hpp>
#include <foundry/mods/GameplayWatch.hpp>
#include <foundry/mods/Manifest.hpp>
#include <foundry/mods/ModImports.hpp>
#include <foundry/mods/ModManager.hpp>
#include <foundry/translation/TranslationRules.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <runner/Context.hpp>

#include <filesystem>
#include <memory>
#include <optional>

namespace foundry::debug
{
    class MissionTools;
}

namespace foundry::ui::debug
{
    class DebugOverlay;
    class LogOverlays;
}

namespace foundry
{
    // The runtime, as bRunner starts it: it names what it knows of the game, fixes what
    // BLACK assumed of the console, adds its features and their options, then loads the
    // mods. Made before the
    // title runs and destroyed once it has stopped, when the mods stop first and the
    // features' and fixes' hooks go after.
    class FOUNDRY_API Runtime
    {
    public:
        // manifest is the runtime's own; mods is the mods folder.
        // own is the runtime's package.
        Runtime(runner::Context& runner, const std::filesystem::path& mods, const std::filesystem::path& own, mods::Manifest manifest);
        ~Runtime();
        Runtime(const Runtime&) = delete;
        Runtime& operator=(const Runtime&) = delete;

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

        // The events the runtime and the mods publish.
        events::EventBus& events() noexcept
        {
            return m_Events;
        }

        // The scene stack, which the runtime's and the mods' native screens go on.
        ui::scene::SceneManager& scenes() noexcept
        {
            return m_Scenes;
        }

        // The scenes in place of the front end's movies, the runtime's own pages among them.
        ui::FrontEndPageRegistry& pages() noexcept
        {
            return m_Pages;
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

        mods::ModManager& mods() noexcept
        {
            return m_Mods;
        }

    private:
        // Before anything that calls or hooks the game.
        GSymbolTable m_Symbols;
        fixes::GameFixes m_Fixes;
        // Unless the runner was asked to leave them out, for comparing.
        std::optional<translation::TranslationRules> m_Translation;
        // Before what it runs, which it outlives.
        ui::FrontEndUpdate m_FrontEnd;
        ui::FrameEnd m_FrameEnd;
        // Before what publishes on it, and the mods, whose subscriptions it outlives.
        events::EventBus m_Events;
        // Before what shows text, which it outlives.
        i18n::Internationalization m_Texts;
        // The pages the features add to the options menu, which outlive it.
        ui::options::OptionCatalog m_Options;
        Features m_Features;
        // After the features, whose canvas and input it uses, and before the mods, whose
        // scenes it may hold until it is destroyed after them.
        ui::scene::SceneManager m_Scenes;
        // The scenes in place of the front end's movies, which it takes off before the stack
        // goes, and before the mods, which may replace movies.
        ui::FrontEndPageRegistry m_Pages;
        // What F7's does in a mission, with its hooks.
        std::unique_ptr<debug::MissionTools> m_MissionTools;
        // F7's, over the pages, whose scene it takes off first.
        std::unique_ptr<ui::debug::DebugOverlay> m_Debug;
        // F8's and F9's, over the others, whose scenes they take off first.
        std::unique_ptr<ui::debug::LogOverlays> m_Logs;
        mods::ModManager m_Mods;
        // After the mods, which it starts and stops as the game enters and leaves gameplay.
        mods::GameplayWatch m_Gameplay;
        mods::ModImports m_Imports;
    };

    // The runtime, from before the mods start until it stops: what mods reach its parts
    // through.
    FOUNDRY_API Runtime& runtime() noexcept;
}
