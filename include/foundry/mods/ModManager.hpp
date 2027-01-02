#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <foundry/Native.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/mods/LoadOrder.hpp>
#include <foundry/mods/Manifest.hpp>
#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <foundry/mods/ModSession.hpp>
#include <runner/platform/SharedLibrary.hpp>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace foundry::mods
{
    /// An installed mod, as the MODS page lists it.
    struct ModEntry
    {
        InstalledMod Package; ///< Copy of the installation selected for the current catalog.
        /// What becomes of it: Enabled, Disabled, Restart to enable or to disable, Unloading, Requires and the
        /// mod it waits for, Waiting for gameplay or for frontend, Load failed, or why it cannot load.
        std::string Status;
        /// Finds the first mod in the plan that requires this package>Dependent's display name or an empty
        /// string.
        std::string Blocker;
        /// What it needs, by name, with the versions it accepts.
        std::vector<std::string> Dependencies;
        /// Whether the user has it on, or it is always active.
        bool Enabled = false;
        /// Whether it started in this run.
        bool Loaded = false;
        /// Whether it starts at the next run and not in this one, or the other way.
        bool PendingRestart = false;
        /// Whether it starts and stops as it is turned on and off.
        bool Reloadable = false;
    };

    /// Discovers and starts mods in dependency order, giving each library its own ModContext. At shutdown the
    /// manager stops them in reverse order and keeps their libraries resident.
    ///
    /// Reloadable mods can start when enabled and their dependencies are ready. They stop when disabled if no
    /// loaded mod names them, even optionally. Gameplay and front-end activation follow the same rules as the
    /// game changes phase.
    ///
    /// @note Perform startup before the title runs, live management on the title thread and destruction after the
    ///       title stops. Closing a live module waits on a worker for hooks to drain. A timeout or a loader
    ///       refusing to unload postpones reuse until restart.
    class FOUNDRY_API ModManager
    {
    public:
        /// Prepares discovery and the shared services for mod contexts.
        ///
        /// @param session Host context kept alive through shutdown.
        /// @param modsFolder Folder containing installed packages and preferences.
        /// @param ownManifest Runtime identity and version used by dependencies.
        /// @param symbolTable Game symbol registry borrowed by mods through shutdown.
        /// @param configure Supplies per-activation services before entry point validation.
        ModManager(host::Context& session, std::filesystem::path modsFolder, Manifest ownManifest, GSymbolTable& symbolTable, std::function<void(ModSession&, ModContext&)> configure = {});
        /// Joins pending unloads, then stops mods and removes their hooks in reverse startup order.
        ~ModManager();
        /// Keeps running modules and unload workers with one manager.
        ModManager(const ModManager&) = delete;
        /// Keeps running modules and unload workers with one manager.
        ModManager& operator=(const ModManager&) = delete;

        /// Loads and starts the mods. Those that fail are logged and left out, with the mods that need them.
        void Start();
        /// Starts mods with the origin of the runtime selected by bRunner.
        ///
        /// @param runtimeFolder Directory of the active runtime, including an external update or bundled fallback.
        void Start(const runner::package::Path& runtimeFolder);

        /// @return The exact running packages in startup order, excluding the runtime itself.
        /// @note Title thread only. Borrowed until the next mod lifecycle change.
        ///       Imports waiting for a restart never replace entries in this list.
        std::vector<const Manifest*> GetLoadedManifests() const;

        /// Builds a name-sorted snapshot of current and planned mod states.
        ///
        /// @return One entry per selected installation with dependencies and load problems.
        std::vector<ModEntry> GetEntries() const;

        /// @param id Hook in the current machine.
        /// @return A copy of the running mod's ID, or no value for internal or unmanaged hooks.
        /// @note Call on the title thread, as for GetEntries.
        std::optional<std::string> GetHookOwner(bjit::hook::ID id) const;

        /// @param id Registration of a running mod.
        /// @param enabled Whether new calls should enter its callback.
        /// @return False if the registration was removed or belongs to no running mod.
        /// @note Call on the title thread. This never toggles the frame and input hooks hosting the overlay.
        bool SetHookEnabled(bjit::hook::ID id, bool enabled);

        /// Saves a choice, enabling required dependencies too, then applies available live changes.
        ///
        /// @param uuid Selected installation's UUID.
        /// @param on True to enable with dependencies, false to disable.
        /// @return False for an unknown mod, a pending close on enable, a required or always-active mod on
        ///         disable, or a failed save.
        bool SetEnabled(const std::string& uuid, bool on);

        /// Checks whether the next run must pick up changes.
        ///
        /// @return True after an import or while any entry needs a restart.
        bool IsRestartPending() const;

        /// Asks the runner to restart after user confirmation.
        ///
        /// @return False without a presentation service.
        bool RequestRestart() const;

        /// Finds the mods again, once an import has installed some.
        void Installed();

        /// Applies phase-specific changes and retries starts after a library closes.
        ///
        /// @note Run once per title frame. The initial phase is the front end.
        /// @param inGameplay Whether BLACK is now in a level's gameplay.
        void Update(bool inGameplay);

        /// Detects catalog changes after choices, imports, phase updates or unloads.
        ///
        /// @note May be read from any thread.
        /// @return Revision to compare with a previous snapshot.
        std::uint64_t GetRevision() const noexcept
        {
            return revision.load(std::memory_order_acquire);
        }

        /// Locates the installation root.
        ///
        /// @return Path owned by the manager.
        const std::filesystem::path& GetFolder() const noexcept
        {
            return mods;
        }

        /// Exposes the dependency provider loaded by bRunner.
        ///
        /// @return Runtime metadata owned by the manager.
        const Manifest& GetRuntimeManifest() const noexcept
        {
            return runtime;
        }

        /// @return Root of the running package, including its archive prefix if packed.
        const runner::package::Path& GetRuntimeDirectory() const noexcept;

        /// @return Whether bRunner loaded the current runtime from its bundled folder.
        bool IsRuntimeBundled() const noexcept
        {
            return runtimeBundled;
        }

        /// Reads the choices used for discovery.
        ///
        /// @return Live manager state. Copy before starting background work.
        const ModPreferences& GetPreferences() const noexcept
        {
            return preferences;
        }

    private:
        /// State retained while a mod runs and until its last hook has returned.
        struct LoadedMod
        {
            InstalledMod Package; ///< Installation whose code is running, even after a new version is imported.
            /// A reloadable mod's, for it to be closed as it stops.
            std::optional<runner::platform::SharedLibrary> Library;
            std::unique_ptr<hooks::OwnedHookGroup> Hooks; ///< Registrations withdrawn before Stop.
            std::unique_ptr<ModContext> Context;          ///< Services passed by reference to the module at startup.
            std::unique_ptr<ModSession> Session;          ///< Contracts, lifecycle and module-owned state.
        };

        /// A reloadable mod's library closing after it stopped.
        struct Unload
        {
            /// Progress of an asynchronous library close.
            enum class State : std::uint8_t
            {
                Pending, ///< Worker still owns the library and context.
                Closed,  ///< Previous library left the process and may be loaded again.
                /// Kept loaded until the process exits.
                Kept
            };

            std::string UUID;                           ///< Identity barred from a new live start until close completes.
            std::atomic<State> Result = State::Pending; ///< Worker outcome polled by the title thread.
            std::unique_ptr<LoadedMod> Retiring;        ///< Keeps the instance and its dependencies alive until hooks drain.
            std::atomic<bool> Drained = false;          ///< Worker has released the last hook callback.
            std::jthread Worker;                        ///< Waits for callbacks to drain before releasing the context and library.
        };

        /// Opens the package, checks its ABI and starts it with its context.
        ///
        /// @param mod Selected installation from the manager's catalog.
        /// @return False on loader, query, ABI or startup failure, with details logged.
        bool StartMod(const InstalledMod& mod);
        /// Starts the reloadable mods the preferences load and stops those they do not, where they can, as
        /// SetEnabled has changed them.
        void ApplyLive();
        /// Stops one reloadable mod, removes its hooks and schedules closure.
        ///
        /// @param index Valid position in the startup list.
        void StopLive(std::size_t index);
        /// Destroy the drained instance on the title thread and close the library off-thread.
        /// @param unload Retiring activation with no active hooks.
        void FinishUnload(Unload& unload);
        /// Transfers module cleanup to a worker.
        ///
        /// @note Retains the context and code if title threads are still in hooks after five seconds.
        /// @param mod Reloadable module leaving active service.
        void CloseLater(std::unique_ptr<LoadedMod> mod);
        /// Resolves the package's current phase.
        ///
        /// @param mod Selected installation from the manager's catalog.
        /// @return True for matching or unrestricted activation or a package required at all times.
        bool IsActive(const InstalledMod& mod) const;
        /// Traverses required dependencies of always-active packages.
        ///
        /// @param mod Selected installation from the manager's catalog.
        /// @return True if this installation is always active or needed by one at any depth.
        bool AlwaysActive(const InstalledMod& mod) const;
        /// Tests whether a previous instance blocks a fresh load.
        ///
        /// @param uuid Selected installation's UUID.
        /// @return True while closure is pending or the library had to stay loaded.
        bool IsClosing(const std::string& uuid) const;
        /// Checks a dependency against the runtime and current modules.
        ///
        /// @param reference Named ID or UUID of a dependency.
        /// @return True for a running provider.
        bool IsStarted(const std::string& reference) const;
        /// Finds the first mod in the plan that requires this package.
        ///
        /// @param uuid Selected installation's UUID.
        /// @param plan Next startup order, including enabled dependencies.
        /// @return Dependent's display name or an empty string.
        std::string Blocker(const std::string& uuid, const LoadPlan& plan) const;

        host::Context& hostContext;                                      ///< Host services shared with running mods.
        std::filesystem::path mods;                                      ///< Installation and preferences root.
        Manifest runtime;                                                ///< Metadata of the runtime itself.
        GSymbolTable& symbols;                                           ///< Game symbol registry shared by mod contexts.
        std::function<void(ModSession&, ModContext&)> configureServices; ///< Services supplied by the running subsystems.
        /// In the order they started.
        std::vector<std::unique_ptr<LoadedMod>> started;
        ModPreferences preferences;                    ///< Most recently loaded or successfully saved choices.
        std::map<std::string, InstalledMod> installed; ///< Selected package per UUID after the last discovery pass.
        std::set<std::string> loaded;                  ///< UUIDs of modules currently started.
        std::set<std::string> failed;                  ///< UUIDs whose startup failed, cleared for reloadable mods when disabled.
        bool runtimeBundled = true;                    ///< Source of the active runtime, unchanged until restart.
        bool imported = false;                         ///< Whether a package import requires rediscovery on restart.
        bool gameplay = false;                         ///< Last observed phase, initially the front end.
        /// Whether a mod to start waits for its last library to close.
        bool retry = false;
        std::atomic<std::uint64_t> revision = 0; ///< Change counter published by title and unload threads.
        /// Last, so that their workers stop before what they use goes.
        std::vector<std::unique_ptr<Unload>> unloads;
    };
}
