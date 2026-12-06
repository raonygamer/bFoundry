#pragma once

#include <blackout/Export.hpp>

#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/mods/LoadOrder.hpp>
#include <blackout/mods/Manifest.hpp>
#include <blackout/mods/ModDiscovery.hpp>
#include <blackout/mods/ModPreferences.hpp>
#include <blackout/mods/ServiceTable.hpp>
#include <blackout/platform/SharedLibrary.hpp>
#include <blackout/symbols/SymbolRegistry.hpp>

#include <blackout/Mod.hpp>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace blackout::mods
{
    // An installed mod, as the MODS page lists it.
    struct ModEntry
    {
        InstalledMod Package;
        // What becomes of it: Enabled, Disabled, Restart to enable or to disable,
        // Unloading, Requires and the mod it waits for, Waiting for gameplay or for frontend,
        // Load failed, or why it cannot load.
        std::string Status;
        // The name of a mod that needs it, which keeps it on; empty where none does.
        std::string Blocker;
        // What it needs, by name, with the versions it accepts.
        std::vector<std::string> Dependencies;
        // Whether the user has it on, or it is always active.
        bool Enabled = false;
        // Whether it started in this run.
        bool Loaded = false;
        // Whether it starts at the next run and not in this one, or the other way.
        bool PendingRestart = false;
        // Whether it starts and stops as it is turned on and off.
        bool Reloadable = false;
    };

    // The mods the runtime loads from the mods folder: it finds them, orders them by what
    // they need, loads each library and starts it with its ModContext, before the title
    // runs. They stop as it is destroyed, once the title has stopped, in the reverse order.
    // Their libraries stay loaded until the process exits.
    //
    // A mod whose manifest has "reloadable" starts as the user turns it on while the title
    // runs, where what it needs is loaded or starts too, and stops as the user turns it off,
    // where no loaded mod names it: its library is closed on a thread of its own once no
    // title thread runs its hooks, nobody holds its services, and the system lets it go.
    // Where any of that fails, the library stays, and the mod waits for the next run. One
    // whose "activation" is gameplay or frontend starts and stops that way as the game
    // enters and leaves a level's gameplay.
    class BLACKOUT_API ModManager
    {
    public:
        // runtime is the runtime's own manifest, which mods depend on by its ID; symbols
        // is the game's symbol table, which mods name symbols in.
        ModManager(brunner::RunnerContext& runner, std::filesystem::path mods, Manifest runtime, symbols::SymbolRegistry& symbols);
        ~ModManager();
        ModManager(const ModManager&) = delete;
        ModManager& operator=(const ModManager&) = delete;

        // Loads and starts the mods. Those that fail are logged and left out, with the mods
        // that need them.
        void start();

        // The installed mods, by name, as they are and will be at the next run. On the
        // title's thread, as the rest that follows.
        std::vector<ModEntry> entries() const;

        // Turns the mod with uuid on, with what it needs, or off, for the next run, and
        // keeps the choice: false where it cannot be, as for a mod always active, one
        // another needs, or one whose library is still closing. Mods with "reloadable"
        // start or stop now.
        bool setEnabled(const std::string& uuid, bool on);

        // Whether the next run loads other mods than this one: after a choice or an import.
        bool restartPending() const;

        // Finds the mods again, once an import has installed some.
        void installed();

        // Each frame: whether the game is in a level's gameplay, rather than the front end.
        // Starts and stops the mods whose activation waits for it as it changes, and starts
        // those that waited for their last library to close once it has. Before the title
        // runs, the game is in the front end.
        void update(bool gameplay);

        // Changes as entries() does: after a choice, an import, or as a mod's library has
        // closed. Any thread.
        std::uint64_t revision() const noexcept
        {
            return m_Revision.load(std::memory_order_acquire);
        }

        const std::filesystem::path& folder() const noexcept
        {
            return m_Mods;
        }

        const Manifest& runtimeManifest() const noexcept
        {
            return m_Runtime;
        }

        const ModPreferences& preferences() const noexcept
        {
            return m_Preferences;
        }

        // The services the runtime and the mods offer.
        ServiceTable& services() noexcept
        {
            return m_Services;
        }

    private:
        struct LoadedMod
        {
            InstalledMod Package;
            // A reloadable mod's, for it to be closed as it stops.
            std::optional<platform::SharedLibrary> Library;
            std::unique_ptr<ModServices> Services;
            std::unique_ptr<symbols::OwnedSymbols> Symbols;
            std::unique_ptr<hooks::OwnedHookGroup> Hooks;
            std::unique_ptr<ModContext> Context;
            const ModModule* Module = nullptr;
        };

        // A reloadable mod's library closing after it stopped.
        struct Unload
        {
            enum class State : std::uint8_t
            {
                Pending,
                Closed,
                // Kept loaded until the process exits.
                Kept
            };

            std::string UUID;
            std::atomic<State> Result = State::Pending;
            std::jthread Worker;
        };

        // Loads and starts mod; false, logged, where it does not start.
        bool startMod(const InstalledMod& mod);
        // Starts the reloadable mods the preferences load and stops those they do not, where they
        // can, as setEnabled has changed them.
        void applyLive();
        // Stops the started mod at index while the title runs and closes its library after.
        void stopLive(std::size_t index);
        // Withdraws a reloadable mod's services and symbols, its hooks removed, and closes its
        // library on a thread of its own once nothing runs its code.
        void closeLater(std::unique_ptr<LoadedMod> mod);
        // Whether mod's activation lets it run now: always, where it is always active.
        bool active(const InstalledMod& mod) const;
        // Whether mod is always active or needed by one that is.
        bool alwaysActive(const InstalledMod& mod) const;
        // Whether a library of uuid's mod is closing, or stays though it stopped.
        bool closing(const std::string& uuid) const;
        // Whether the mod or the runtime reference names has started.
        bool started(const std::string& reference) const;
        // The name of a mod to load at the next run that needs uuid's mod, or empty.
        std::string blocker(const std::string& uuid, const LoadPlan& plan) const;

        brunner::RunnerContext& m_Runner;
        std::filesystem::path m_Mods;
        Manifest m_Runtime;
        symbols::SymbolRegistry& m_Symbols;
        ServiceTable m_Services;
        // In the order they started.
        std::vector<std::unique_ptr<LoadedMod>> m_Started;
        ModPreferences m_Preferences;
        std::map<std::string, InstalledMod> m_Installed;
        std::set<std::string> m_Loaded;
        std::set<std::string> m_Failed;
        bool m_Imported = false;
        bool m_Gameplay = false;
        // Whether a mod to start waits for its last library to close.
        bool m_Retry = false;
        std::atomic<std::uint64_t> m_Revision = 0;
        // Last, so that their workers stop before what they use goes.
        std::vector<std::unique_ptr<Unload>> m_Unloads;
    };
}
