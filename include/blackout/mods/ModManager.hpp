#pragma once

#include <blackout/Export.hpp>

#include <blackout/hooks/OwnedHookGroup.hpp>
#include <blackout/mods/Manifest.hpp>
#include <blackout/mods/ModDiscovery.hpp>
#include <blackout/mods/ServiceTable.hpp>
#include <blackout/symbols/SymbolRegistry.hpp>

#include <blackout/Mod.hpp>

#include <filesystem>
#include <memory>
#include <vector>

namespace blackout::mods
{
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

        brunner::RunnerContext& m_Runner;
        std::filesystem::path m_Mods;
        Manifest m_Runtime;
        symbols::SymbolRegistry& m_Symbols;
        ServiceTable m_Services;
        // In the order they started.
        std::vector<std::unique_ptr<LoadedMod>> m_Started;
    };
}
