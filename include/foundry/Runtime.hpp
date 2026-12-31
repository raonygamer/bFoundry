#pragma once

#include <runner/package/Path.hpp>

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

#include <foundry/host/Context.hpp>

#include <filesystem>
#include <memory>
#include <optional>

namespace foundry::arsenal
{
    class AmmoRegistry;
}

namespace foundry::assets
{
    class Loader;
}

namespace foundry::network
{
    class NetworkContextRegistry;
    class NetworkService;
}

namespace foundry::debug
{
    class MissionTools;
    class Performance;
}

namespace foundry::debug::http
{
    class Server;
}

namespace foundry::ui::screens
{
    class UpdatePrompt;
}

namespace foundry::ui::debug
{
    class DebugOverlay;
    class InstructionPanel;
    class LogOverlays;
}

namespace foundry
{
    /// Owns the runtime services shared with mods for one execution of BLACK.
    ///
    /// Before title execution, the runtime resolves symbols, fixes assumptions the game made about the console,
    /// installs features and options, then starts mods. All service references it returns are borrowed and expire
    /// at shutdown.
    class FOUNDRY_API Runtime
    {
    public:
        /// Creates the runtime and starts the enabled mods in dependency order.
        ///
        /// @param session Platform and title services kept alive through shutdown.
        /// @param modsFolder Directory containing the installed mod packages.
        /// @param own Root of the runtime package.
        /// @param manifest Runtime package manifest used to resolve dependencies and data paths.
        Runtime(host::Context& session, const std::filesystem::path& modsFolder, const runner::package::Path& own, mods::Manifest manifest);
        /// Create the runtime with a launch-time decision about local debug input.
        /// @param session Platform and title services kept alive through shutdown.
        /// @param modsFolder Directory containing the installed mod packages.
        /// @param own Root of the runtime package.
        /// @param manifest Runtime package manifest used to resolve dependencies and data paths.
        /// @param cheats Allow the interactive debug workspace on a windowed session.
        Runtime(host::Context& session, const std::filesystem::path& modsFolder, const runner::package::Path& own, mods::Manifest manifest, bool cheats);
        /// Stops the mods after title execution, before removing feature and fix hooks.
        ~Runtime();
        /// Keeps a single owner of the running title's services.
        Runtime(const Runtime&) = delete;
        /// Prevents replacement of active runtime services.
        Runtime& operator=(const Runtime&) = delete;

        /// Checks the timing policy selected by the game fixes.
        ///
        /// @return True if the game clock follows the elapsed time between frames.
        bool UsesFrameTime() const noexcept
        {
            return fixes.UsesFrameTime();
        }

        /// Accesses the shared title registry.
        ///
        /// @return Table of symbols registered by the runtime and mods.
        GSymbolTable& GetSymbols() noexcept
        {
            return symbols;
        }

        /// Accesses the title compatibility hooks.
        ///
        /// @return Game fixes installed at startup.
        fixes::GameFixes& GetFixes() noexcept
        {
            return fixes;
        }

        /// Accesses the front end's per-frame callbacks.
        ///
        /// @return Dispatcher running between input polling and page updates.
        ui::FrontEndUpdate& GetFrontEnd() noexcept
        {
            return frontEnd;
        }

        /// Accesses the final drawing stage.
        ///
        /// @return Dispatcher for handlers run before presentation.
        ui::FrameEnd& GetFrameEnd() noexcept
        {
            return frameEnd;
        }

        /// Connects mods to events published by the runtime and other mods.
        ///
        /// @return Shared event bus.
        events::EventBus& GetEvents() noexcept
        {
            return events;
        }

        /// Shares the title-thread debug commands with mods and automated runs.
        ///
        /// @return Mounted game assets, shared by missions, mods and the debugger.
        assets::Loader& GetAssets() noexcept;

        /// Accesses the kinds of ammunition, BLACK's own and those mods add.
        ///
        /// @return Registry owning their limits and reserves.
        arsenal::AmmoRegistry& GetAmmo() noexcept
        {
            return *ammo;
        }

        /// @return Runtime-owned tools, available even with no overlay open.
        debug::MissionTools& GetMissionTools() noexcept
        {
            return *missionTools;
        }

        /// @return Host and title counters available during gameplay and debugger stops.
        debug::Performance& GetPerformance() noexcept
        {
            return *performance;
        }

        /// Accesses the native screen stack.
        ///
        /// @return Scene manager for the runtime and mods.
        ui::scene::SceneManager& GetScenes() noexcept
        {
            return scenes;
        }

        /// Accesses the mapping from title movies to native scenes.
        ///
        /// @return Registry containing built-in pages and mod replacements.
        ui::FrontEndPageRegistry& GetPages() noexcept
        {
            return pages;
        }

        /// Accesses language and localization services.
        ///
        /// @return Catalog and game resource integration for this runtime.
        i18n::Internationalization& GetTexts() noexcept
        {
            return texts;
        }

        /// Accesses the options menu definitions.
        ///
        /// @return Page and row catalog shared with mods.
        ui::options::OptionCatalog& GetOptions() noexcept
        {
            return options;
        }

        /// Accesses optional game enhancements.
        ///
        /// @return Installed runtime features and their settings.
        Features& GetFeatures() noexcept
        {
            return features;
        }

        /// Accesses the runtime's package dialog and pending import.
        ///
        /// @return Import service shared across front-end transitions.
        mods::ModImports& GetImports() noexcept
        {
            return imports;
        }

        /// @return Network services registered by active mods on the title thread.
        network::NetworkContextRegistry& GetNetworkContexts() noexcept;

        /// Retrieves the manager responsible for mod lifetimes.
        ///
        /// @return Manager of installed packages and active modules.
        mods::ModManager& GetMods() noexcept
        {
            return mods;
        }

        /// @param id Machine rule registration.
        /// @return Whether this rule belongs to the runtime.
        bool OwnsRule(bjit::translate::RuleID id) const
        {
            return translation && translation->Owns(id);
        }

        /// @return Whether the window loop can display the instruction inspector.
        bool HasInstructionPanel() const noexcept
        {
            return inspector != nullptr;
        }

        /// Asks the window thread to display CPU controls when available.
        void OpenInstructionPanel();
        /// Requests the inspector to return input after an external resume.
        void DismissInstructionPanel();

    private:
        /// Symbol registry initialized before any service calls or hooks title code.
        GSymbolTable symbols;
        fixes::GameFixes fixes; ///< Compatibility adjustments for running the console title on the host.
        /// Kinds of ammunition that outlive the weapons and mods using them.
        std::unique_ptr<arsenal::AmmoRegistry> ammo;
        /// Translation rules omitted when disabled for comparison in the session.
        std::optional<translation::TranslationRules> translation;
        /// Front-end update dispatcher kept alive until its clients are gone.
        ui::FrontEndUpdate frontEnd;
        ui::FrameEnd frameEnd; ///< End-of-frame drawing dispatcher used by scenes and overlays.
        /// Event bus that outlives publishers and mod subscriptions.
        events::EventBus events;
        /// Localization service that outlives text consumers.
        i18n::Internationalization texts;
        /// Shared page definitions that outlive the active options menu.
        ui::options::OptionCatalog options;
        Features features; ///< User-configurable services supporting the scene stack.
        /// Stack using the feature canvas and controls, kept alive while mods may have scenes on it.
        ui::scene::SceneManager scenes;
        /// Replacement pages removed before the scene stack is destroyed, available for mods to extend.
        ui::FrontEndPageRegistry pages;
        /// Mission commands and hooks used by the F7 overlay.
        std::unique_ptr<debug::MissionTools> missionTools;
        std::unique_ptr<debug::Performance> performance; ///< Counter sampler shared by the panels and automation.
        /// F7 panel removed from the stack before the underlying pages.
        std::unique_ptr<ui::debug::DebugOverlay> debug;
        /// F8 and F9 overlays removed before the other screens.
        std::unique_ptr<ui::debug::LogOverlays> logs;

        /// Keeps GetRuntime available until the last mod has stopped, even on startup failure.
        struct Publication
        {
            /// @param runtime Session whose services are ready for mod callbacks.
            explicit Publication(Runtime& runtime) noexcept;
            /// Clears the reference once no more callbacks are possible.
            ~Publication();
        };

        std::unique_ptr<network::NetworkService> networkService; ///< Outlives mod network handlers.
        Publication publication;                                 ///< Runtime reference shared with active mods.
        mods::ModManager mods;                                   ///< Mod lifetimes ending before the services their callbacks use.
        /// Starts and stops affected mods on gameplay transitions, detached before mod shutdown.
        mods::GameplayWatch gameplay;
        mods::ModImports imports;                                ///< Package picker and staging work completed before the manager is destroyed.
        std::unique_ptr<ui::debug::InstructionPanel> inspector;  ///< Independent inspector owned by the window thread.
        std::unique_ptr<debug::http::Server> server;             ///< Stops before all services it can query.
        std::unique_ptr<ui::screens::UpdatePrompt> updatePrompt; ///< Joins the transfer before the presentation and event bus stop.
    };

    /// Provides access to runtime services from mod startup through shutdown.
    ///
    /// @return Borrowed reference to the active runtime.
    /// @note Call only while the runtime is active, including from mod Start and Stop callbacks.
    FOUNDRY_API Runtime& GetRuntime() noexcept;
}
