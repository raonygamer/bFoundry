#include <blackout/mods/ModManager.hpp>

#include <blackout/mods/LoadOrder.hpp>
#include <blackout/mods/ModPreferences.hpp>
#include <blackout/platform/SharedLibrary.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <map>
#include <ranges>
#include <set>
#include <utility>

namespace blackout::mods
{
    ModManager::ModManager(brunner::RunnerContext& runner, std::filesystem::path mods, Manifest runtime, symbols::SymbolRegistry& symbols) :
        m_Runner(runner),
        m_Mods(std::move(mods)),
        m_Runtime(std::move(runtime)),
        m_Symbols(symbols)
    {
    }

    ModManager::~ModManager()
    {
        for (const std::unique_ptr<LoadedMod>& mod : m_Started | std::views::reverse)
        {
            mod->Module->Stop();
            mod->Hooks.reset();
            m_Services.withdraw(mod.get());
            m_Symbols.withdraw(mod.get());
        }
    }

    void ModManager::start()
    {
        const ModPreferences preferences = ModPreferences::load(m_Mods);
        const std::map<std::string, InstalledMod> installed = ModDiscovery::find(m_Mods, m_Runtime, preferences);
        std::set<std::string> failed;
        for (const InstalledMod* mod : LoadOrder::plan(installed, m_Runtime, preferences))
        {
            // A mod whose dependency did not start does not start either.
            const auto missing = std::ranges::find_if(mod->Info.Dependencies, [&](const Dependency& dependency)
            {
                return !dependency.Optional && std::ranges::any_of(installed, [&](const auto& entry)
                {
                    return failed.contains(entry.first) && (entry.first == dependency.Reference || entry.second.Info.ID == dependency.Reference);
                });
            });
            if (missing != mod->Info.Dependencies.end())
            {
                Logger::warn("the mod {} {} is not started: {} did not start", mod->Info.Name, mod->Info.VersionText, missing->Reference);
                failed.insert(mod->Info.UUID);
                continue;
            }
            if (!startMod(*mod))
            {
                failed.insert(mod->Info.UUID);
            }
        }
    }

    bool ModManager::startMod(const InstalledMod& mod)
    {
        auto library = platform::SharedLibrary::open(mod.Library);
        if (!library)
        {
            Logger::error("cannot load the mod {} {}: {}", mod.Info.Name, mod.Info.VersionText, library.error());
            return false;
        }
        const auto query = library->function<QueryMod>(QueryModSymbol);
        const ModModule* module = query ? query(ModABIVersion) : nullptr;
        if (!module || !module->compatible())
        {
            Logger::error("the mod {} {} has no BlackoutQueryMod for mod API {}", mod.Info.Name, mod.Info.VersionText, ModABIVersion);
            return false;
        }
        // From Start on, its hooks and services may run from the library.
        library->keep();
        auto loaded = std::make_unique<LoadedMod>();
        loaded->Package = mod;
        loaded->Module = module;
        loaded->Services = std::make_unique<ModServices>(m_Services, loaded.get());
        loaded->Symbols = std::make_unique<symbols::OwnedSymbols>(m_Symbols, loaded.get());
        loaded->Hooks = std::make_unique<hooks::OwnedHookGroup>(*m_Runner.Recompiler);
        const std::string& name = loaded->Package.Info.ID.empty() ? loaded->Package.Info.UUID : loaded->Package.Info.ID;
        std::filesystem::path data = m_Mods / "data" / name;
        std::error_code error;
        std::filesystem::create_directories(data, error);
        loaded->Context = std::make_unique<ModContext>(ModContext{ m_Runner, name, loaded->Package.Directory, std::move(data), *loaded->Services, *loaded->Symbols, *loaded->Hooks });
        if (!module->Start(*loaded->Context))
        {
            Logger::error("the mod {} {} did not start", mod.Info.Name, mod.Info.VersionText);
            m_Services.withdraw(loaded.get());
            m_Symbols.withdraw(loaded.get());
            loaded->Hooks.reset();
            return false;
        }
        Logger::info("started {} {}{}", mod.Info.Name, mod.Info.VersionText, mod.Bundled ? ", bundled" : "");
        m_Started.push_back(std::move(loaded));
        return true;
    }
}
