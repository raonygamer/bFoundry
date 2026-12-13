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
        // manifest is the runtime's own; modsFolder is the mods folder.
        // own is the runtime's package.
        Runtime(runner::Context& runner, const std::filesystem::path& modsFolder, const std::filesystem::path& own, mods::Manifest manifest);
        ~Runtime();
        Runtime(const Runtime&) = delete;
        Runtime& operator=(const Runtime&) = delete;

        // Whether the game's clock follows the time frames take.
        bool UsesFrameTime() const noexcept
        {
            return fixes.UsesFrameTime();
        }

        // The runtime's parts, for mods to work with.
        GSymbolTable& GetSymbols() noexcept
        {
            return symbols;
        }

        fixes::GameFixes& GetFixes() noexcept
        {
            return fixes;
        }

        ui::FrontEndUpdate& GetFrontEnd() noexcept
        {
            return frontEnd;
        }

        ui::FrameEnd& GetFrameEnd() noexcept
        {
            return frameEnd;
        }

        // The events the runtime and the mods publish.
        events::EventBus& GetEvents() noexcept
        {
            return events;
        }

        // The scene stack, which the runtime's and the mods' native screens go on.
        ui::scene::SceneManager& GetScenes() noexcept
        {
            return scenes;
        }

        // The scenes in place of the front end's movies, the runtime's own pages among them.
        ui::FrontEndPageRegistry& GetPages() noexcept
        {
            return pages;
        }

        i18n::Internationalization& GetTexts() noexcept
        {
            return texts;
        }

        ui::options::OptionCatalog& GetOptions() noexcept
        {
            return options;
        }

        Features& GetFeatures() noexcept
        {
            return features;
        }

        mods::ModManager& GetMods() noexcept
        {
            return mods;
        }

    private:
        // Before anything that calls or hooks the game.
        GSymbolTable symbols;
        fixes::GameFixes fixes;
        // Unless the runner was asked to leave them out, for comparing.
        std::optional<translation::TranslationRules> translation;
        // Before what it runs, which it outlives.
        ui::FrontEndUpdate frontEnd;
        ui::FrameEnd frameEnd;
        // Before what publishes on it, and the mods, whose subscriptions it outlives.
        events::EventBus events;
        // Before what shows text, which it outlives.
        i18n::Internationalization texts;
        // The pages the features add to the options menu, which outlive it.
        ui::options::OptionCatalog options;
        Features features;
        // After the features, whose canvas and input it uses, and before the mods, whose
        // scenes it may hold until it is destroyed after them.
        ui::scene::SceneManager scenes;
        // The scenes in place of the front end's movies, which it takes off before the stack
        // goes, and before the mods, which may replace movies.
        ui::FrontEndPageRegistry pages;
        // What F7's does in a mission, with its hooks.
        std::unique_ptr<debug::MissionTools> missionTools;
        // F7's, over the pages, whose scene it takes off first.
        std::unique_ptr<ui::debug::DebugOverlay> debug;
        // F8's and F9's, over the others, whose scenes they take off first.
        std::unique_ptr<ui::debug::LogOverlays> logs;
        mods::ModManager mods;
        // After the mods, which it starts and stops as the game enters and leaves gameplay.
        mods::GameplayWatch gameplay;
        mods::ModImports imports;
    };

    // The runtime, from before the mods start until it stops: what mods reach its parts
    // through.
    FOUNDRY_API Runtime& GetRuntime() noexcept;
}
