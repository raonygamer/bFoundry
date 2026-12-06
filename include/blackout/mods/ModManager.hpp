#pragma once

#include <blackout/Export.hpp>

#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/mods/LoadOrder.hpp>
#include <blackout/mods/Manifest.hpp>
#include <blackout/mods/ModDiscovery.hpp>
#include <blackout/mods/ModPreferences.hpp>
#include <blackout/mods/ServiceTable.hpp>
#include <blackout/symbols/SymbolRegistry.hpp>

#include <blackout/Mod.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace blackout::mods
{
    // An installed mod, as the MODS page lists it.
    struct ModEntry
    {
        InstalledMod Package;
        // What becomes of it: Enabled, Disabled, Restart to enable or to disable, Load
        // failed, or why it cannot load.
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
    };

    // The mods the runtime loads from the mods folder: it finds them, orders them by what
    // they need, loads each library and starts it with its ModContext, before the title
    // runs. They stop as it is destroyed, once the title has stopped, in the reverse order.
    // Their libraries stay loaded until the process exits.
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
        // keeps the choice: false where it cannot be, as for a mod always active or one
        // another needs.
        bool setEnabled(const std::string& uuid, bool on);

        // Whether the next run loads other mods than this one: after a choice or an import.
        bool restartPending() const;

        // Finds the mods again, once an import has installed some.
        void installed();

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
            std::unique_ptr<ModServices> Services;
            std::unique_ptr<symbols::OwnedSymbols> Symbols;
            std::unique_ptr<hooks::OwnedHookGroup> Hooks;
            std::unique_ptr<ModContext> Context;
            const ModModule* Module = nullptr;
        };

        // Loads and starts mod; false, logged, where it does not start.
        bool startMod(const InstalledMod& mod);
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
    };
}
