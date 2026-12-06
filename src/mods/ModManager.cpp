#include <blackout/mods/ModManager.hpp>

#include <blackout/mods/LoadOrder.hpp>
#include <blackout/mods/ModPreferences.hpp>
#include <blackout/platform/SharedLibrary.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <cctype>
#include <format>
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
        m_Preferences = ModPreferences::load(m_Mods);
        m_Installed = ModDiscovery::find(m_Mods, m_Runtime, m_Preferences);
        const std::map<std::string, InstalledMod>& installed = m_Installed;
        std::set<std::string>& failed = m_Failed;
        const LoadPlan plan = LoadOrder::plan(installed, m_Runtime, m_Preferences);
        for (const auto& [uuid, problem] : plan.Problems)
        {
            const InstalledMod& mod = installed.at(uuid);
            Logger::warn("the mod {} {} is not loaded: {}", mod.Info.Name, mod.Info.VersionText, problem);
        }
        for (const InstalledMod* mod : plan.Order)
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
                continue;
            }
            m_Loaded.insert(mod->Info.UUID);
        }
    }

    std::string ModManager::blocker(const std::string& uuid, const LoadPlan& plan) const
    {
        const InstalledMod& needed = m_Installed.at(uuid);
        for (const InstalledMod* consumer : plan.Order)
        {
            const bool needs = std::ranges::any_of(consumer->Info.Dependencies, [&](const Dependency& dependency)
            {
                return !dependency.Optional && (dependency.Reference == uuid || (!needed.Info.ID.empty() && dependency.Reference == needed.Info.ID));
            });
            if (consumer->Info.UUID != uuid && needs)
            {
                return consumer->Info.Name;
            }
        }
        return {};
    }

    std::vector<ModEntry> ModManager::entries() const
    {
        const LoadPlan plan = LoadOrder::plan(m_Installed, m_Runtime, m_Preferences);
        std::vector<ModEntry> entries;
        for (const auto& [uuid, mod] : m_Installed)
        {
            ModEntry& entry = entries.emplace_back();
            entry.Package = mod;
            entry.Enabled = mod.Info.AlwaysActive || m_Preferences.enabled(uuid, mod.Info.DefaultEnabled);
            entry.Loaded = m_Loaded.contains(uuid);
            const bool loads = LoadOrder::loads(plan, uuid);
            entry.PendingRestart = loads != entry.Loaded && !(loads && m_Failed.contains(uuid));
            if (const auto problem = plan.Problems.find(uuid); problem != plan.Problems.end())
            {
                entry.Status = problem->second;
                entry.Status.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(entry.Status.front())));
            }
            else if (entry.PendingRestart)
            {
                entry.Status = loads ? "Restart to enable" : "Restart to disable";
            }
            else
            {
                entry.Status = entry.Loaded ? "Enabled" : loads ? "Load failed"
                                                                : "Disabled";
            }
            if (loads)
            {
                entry.Blocker = blocker(uuid, plan);
            }
            for (const Dependency& dependency : mod.Info.Dependencies)
            {
                const auto named = std::ranges::find_if(m_Installed, [&](const auto& other)
                {
                    return other.first == dependency.Reference || other.second.Info.ID == dependency.Reference;
                });
                const std::string name = named != m_Installed.end() ? named->second.Info.Name : dependency.Reference == m_Runtime.ID || dependency.Reference == m_Runtime.UUID ? m_Runtime.Name
                                                                                                                                                                               : dependency.Reference;
                entry.Dependencies.push_back(std::format("{} {}{}", name, dependency.Versions.text(), dependency.Optional ? " (optional)" : ""));
            }
        }
        std::ranges::stable_sort(entries, {}, [](const ModEntry& entry)
        {
            return entry.Package.Info.Name;
        });
        return entries;
    }

    bool ModManager::setEnabled(const std::string& uuid, bool on)
    {
        const auto found = m_Installed.find(uuid);
        if (found == m_Installed.end())
        {
            return false;
        }
        ModPreferences chosen = m_Preferences;
        if (on)
        {
            // With what it needs, which would load for it anyway.
            std::vector<const InstalledMod*> pending = { &found->second };
            std::set<std::string> seen;
            while (!pending.empty())
            {
                const InstalledMod* mod = pending.back();
                pending.pop_back();
                if (!seen.insert(mod->Info.UUID).second)
                {
                    continue;
                }
                chosen.setEnabled(mod->Info.UUID, true);
                for (const Dependency& dependency : mod->Info.Dependencies)
                {
                    const auto needed = std::ranges::find_if(m_Installed, [&](const auto& other)
                    {
                        return other.first == dependency.Reference || other.second.Info.ID == dependency.Reference;
                    });
                    if (!dependency.Optional && needed != m_Installed.end())
                    {
                        pending.push_back(&needed->second);
                    }
                }
            }
        }
        else
        {
            if (found->second.Info.AlwaysActive || !blocker(uuid, LoadOrder::plan(m_Installed, m_Runtime, m_Preferences)).empty())
            {
                return false;
            }
            chosen.setEnabled(uuid, false);
        }
        if (chosen == m_Preferences)
        {
            return true;
        }
        if (!chosen.save(m_Mods))
        {
            return false;
        }
        m_Preferences = std::move(chosen);
        return true;
    }

    bool ModManager::restartPending() const
    {
        return m_Imported || std::ranges::any_of(entries(), &ModEntry::PendingRestart);
    }

    void ModManager::installed()
    {
        m_Preferences = ModPreferences::load(m_Mods);
        m_Installed = ModDiscovery::find(m_Mods, m_Runtime, m_Preferences);
        m_Imported = true;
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
