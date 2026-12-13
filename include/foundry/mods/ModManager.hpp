#pragma once

#include <foundry/Export.hpp>

#include <foundry/GSymbolTable.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/mods/LoadOrder.hpp>
#include <foundry/mods/Manifest.hpp>
#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <foundry/platform/SharedLibrary.hpp>

#include <foundry/Mod.hpp>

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

namespace foundry::mods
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
    // title thread runs its hooks and the system lets it go.
    // Where any of that fails, the library stays, and the mod waits for the next run. One
    // whose "activation" is gameplay or frontend starts and stops that way as the game
    // enters and leaves a level's gameplay.
    class FOUNDRY_API ModManager
    {
    public:
        // ownManifest is the runtime's own manifest, which mods depend on by its ID; symbolTable
        // is the game's symbol table, which mods name symbols in.
        ModManager(runner::Context& runnerContext, std::filesystem::path modsFolder, Manifest ownManifest, GSymbolTable& symbolTable);
        ~ModManager();
        ModManager(const ModManager&) = delete;
        ModManager& operator=(const ModManager&) = delete;

        // Loads and starts the mods. Those that fail are logged and left out, with the mods
        // that need them.
        void Start();

        // The installed mods, by name, as they are and will be at the next run. On the
        // title's thread, as the rest that follows.
        std::vector<ModEntry> GetEntries() const;

        // Turns the mod with uuid on, with what it needs, or off, for the next run, and
        // keeps the choice: false where it cannot be, as for a mod always active, one
        // another needs, or one whose library is still closing. Mods with "reloadable"
        // start or stop now.
        bool SetEnabled(const std::string& uuid, bool on);

        // Whether the next run loads other mods than this one: after a choice or an import.
        bool IsRestartPending() const;

        // Finds the mods again, once an import has installed some.
        void Installed();

        // Each frame: whether the game is in a level's gameplay, rather than the front end.
        // Starts and stops the mods whose activation waits for it as it changes, and starts
        // those that waited for their last library to close once it has. Before the title
        // runs, the game is in the front end.
        void Update(bool inGameplay);

        // Changes as GetEntries() does: after a choice, an import, or as a mod's library has
        // closed. Any thread.
        std::uint64_t GetRevision() const noexcept
        {
            return revision.load(std::memory_order_acquire);
        }

        const std::filesystem::path& GetFolder() const noexcept
        {
            return mods;
        }

        const Manifest& GetRuntimeManifest() const noexcept
        {
            return runtime;
        }

        const ModPreferences& GetPreferences() const noexcept
        {
            return preferences;
        }

    private:
        struct LoadedMod
        {
            InstalledMod Package;
            // A reloadable mod's, for it to be closed as it stops.
            std::optional<platform::SharedLibrary> Library;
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
        bool StartMod(const InstalledMod& mod);
        // Starts the reloadable mods the preferences load and stops those they do not, where they
        // can, as SetEnabled has changed them.
        void ApplyLive();
        // Stops the started mod at index while the title runs and closes its library after.
        void StopLive(std::size_t index);
        // Withdraws a reloadable mod's symbols, its hooks removed, and closes its
        // library on a thread of its own once nothing runs its code.
        void CloseLater(std::unique_ptr<LoadedMod> mod);
        // Whether mod's activation lets it run now: always, where it is always active.
        bool IsActive(const InstalledMod& mod) const;
        // Whether mod is always active or needed by one that is.
        bool AlwaysActive(const InstalledMod& mod) const;
        // Whether a library of uuid's mod is closing, or stays though it stopped.
        bool IsClosing(const std::string& uuid) const;
        // Whether the mod or the runtime reference names has started.
        bool IsStarted(const std::string& reference) const;
        // The name of a mod to load at the next run that needs uuid's mod, or empty.
        std::string Blocker(const std::string& uuid, const LoadPlan& plan) const;

        runner::Context& runner;
        std::filesystem::path mods;
        Manifest runtime;
        GSymbolTable& symbols;
        // In the order they started.
        std::vector<std::unique_ptr<LoadedMod>> started;
        ModPreferences preferences;
        std::map<std::string, InstalledMod> installed;
        std::set<std::string> loaded;
        std::set<std::string> failed;
        bool imported = false;
        bool gameplay = false;
        // Whether a mod to start waits for its last library to close.
        bool retry = false;
        std::atomic<std::uint64_t> revision = 0;
        // Last, so that their workers stop before what they use goes.
        std::vector<std::unique_ptr<Unload>> unloads;
    };
}
