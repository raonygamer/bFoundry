#include <blackout/mods/ModManager.hpp>

#include <blackout/mods/LoadOrder.hpp>
#include <blackout/mods/ModPreferences.hpp>
#include <blackout/platform/SharedLibrary.hpp>

#include <blackout/Logger.hpp>

#include <bjit/HookManager.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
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

    namespace
    {
        // Whether reference names mod, by its UUID or its ID.
        bool names(const std::string& reference, const InstalledMod& mod)
        {
            return reference == mod.Info.UUID || (!mod.Info.ID.empty() && reference == mod.Info.ID);
        }
    }

    ModManager::~ModManager()
    {
        // The libraries closing go first; the title has stopped, so their waits end at once.
        m_Unloads.clear();
        for (const std::unique_ptr<LoadedMod>& mod : m_Started | std::views::reverse)
        {
            mod->Module->Stop();
            mod->Hooks.reset();
            m_Services.withdraw(mod.get());
            m_Symbols.withdraw(mod.get());
            // bJIT keeps the functions of the hooks it removed until it goes, after this.
            if (mod->Library)
            {
                mod->Library->keep();
            }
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
            Logger::warn("mods: {} {} skipped: {}", mod.Info.Name, mod.Info.VersionText, problem);
        }
        for (const InstalledMod* mod : plan.Order)
        {
            // A reloadable mod whose activation waits starts as the game gets there.
            if (!active(*mod))
            {
                continue;
            }
            // A mod whose dependency did not start does not start either. A reloadable one
            // starts once it has.
            const auto missing = std::ranges::find_if(mod->Info.Dependencies, [&](const Dependency& dependency)
            {
                return !dependency.Optional && !started(dependency.Reference);
            });
            if (missing != mod->Info.Dependencies.end())
            {
                if (!mod->Info.Reloadable)
                {
                    Logger::warn("mods: {} {} skipped: dependency {} not started", mod->Info.Name, mod->Info.VersionText, missing->Reference);
                    failed.insert(mod->Info.UUID);
                }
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

    bool ModManager::active(const InstalledMod& mod) const
    {
        if (mod.Info.Activation == ModActivation::Always || alwaysActive(mod))
        {
            return true;
        }
        return (mod.Info.Activation == ModActivation::Gameplay) == m_Gameplay;
    }

    bool ModManager::alwaysActive(const InstalledMod& mod) const
    {
        // Always active, or needed by one that is, at any depth.
        std::vector<const InstalledMod*> pending;
        for (const auto& [uuid, other] : m_Installed)
        {
            if (other.Info.AlwaysActive)
            {
                pending.push_back(&other);
            }
        }
        std::set<const InstalledMod*> seen;
        while (!pending.empty())
        {
            const InstalledMod* const current = pending.back();
            pending.pop_back();
            if (current == &mod)
            {
                return true;
            }
            if (!seen.insert(current).second)
            {
                continue;
            }
            for (const Dependency& dependency : current->Info.Dependencies)
            {
                const auto needed = std::ranges::find_if(m_Installed, [&](const auto& other)
                {
                    return names(dependency.Reference, other.second);
                });
                if (!dependency.Optional && needed != m_Installed.end())
                {
                    pending.push_back(&needed->second);
                }
            }
        }
        return false;
    }

    void ModManager::update(bool gameplay)
    {
        const bool changed = gameplay != m_Gameplay && std::ranges::any_of(m_Installed, [](const auto& entry)
        {
            return entry.second.Info.Activation != ModActivation::Always;
        });
        m_Gameplay = gameplay;
        const bool closed = m_Retry && std::ranges::any_of(m_Unloads, [](const std::unique_ptr<Unload>& unload)
        {
            return unload->Result == Unload::State::Closed;
        });
        if (changed || closed)
        {
            applyLive();
            m_Revision.fetch_add(1, std::memory_order_release);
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
            entry.Reloadable = mod.Info.Reloadable;
            const bool unloading = std::ranges::any_of(m_Unloads, [&](const std::unique_ptr<Unload>& unload)
            {
                return unload->UUID == uuid && unload->Result == Unload::State::Pending;
            });
            // A reloadable mod whose dependency loads at the next run waits for it, as it
            // starts once that has, rather than for a restart of its own.
            const bool pending = mod.Info.Reloadable && loads && !entry.Loaded && !m_Failed.contains(uuid) && !closing(uuid);
            // One whose activation waits starts as the game gets there, without a restart.
            const bool inactive = pending && !active(mod);
            std::string waiting;
            if (pending && !inactive)
            {
                for (const Dependency& dependency : mod.Info.Dependencies)
                {
                    if (dependency.Optional || started(dependency.Reference))
                    {
                        continue;
                    }
                    const auto needed = std::ranges::find_if(m_Installed, [&](const auto& other)
                    {
                        return names(dependency.Reference, other.second);
                    });
                    waiting = needed != m_Installed.end() ? needed->second.Info.Name : dependency.Reference;
                    break;
                }
            }
            entry.PendingRestart = loads != entry.Loaded && !(loads && m_Failed.contains(uuid)) && waiting.empty() && !inactive && !unloading;
            if (const auto problem = plan.Problems.find(uuid); problem != plan.Problems.end())
            {
                entry.Status = problem->second;
                entry.Status.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(entry.Status.front())));
            }
            else if (unloading)
            {
                entry.Status = "Unloading";
            }
            else if (inactive)
            {
                entry.Status = mod.Info.Activation == ModActivation::Gameplay ? "Waiting for gameplay" : "Waiting for frontend";
            }
            else if (!waiting.empty())
            {
                entry.Status = "Requires " + waiting;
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
        // Its library opened again while the last is still there would keep its state.
        if (on && std::ranges::any_of(m_Unloads, [&](const std::unique_ptr<Unload>& unload)
        {
            return unload->UUID == uuid && unload->Result == Unload::State::Pending;
        }))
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
        applyLive();
        m_Revision.fetch_add(1, std::memory_order_release);
        return true;
    }

    bool ModManager::started(const std::string& reference) const
    {
        return reference == m_Runtime.ID || reference == m_Runtime.UUID || std::ranges::any_of(m_Started, [&](const std::unique_ptr<LoadedMod>& mod)
        {
            return names(reference, mod->Package);
        });
    }

    bool ModManager::closing(const std::string& uuid) const
    {
        return std::ranges::any_of(m_Unloads, [&](const std::unique_ptr<Unload>& unload)
        {
            return unload->UUID == uuid && unload->Result != Unload::State::Closed;
        });
    }

    void ModManager::applyLive()
    {
        std::erase_if(m_Unloads, [](const std::unique_ptr<Unload>& unload)
        {
            return unload->Result == Unload::State::Closed;
        });
        m_Retry = false;
        const LoadPlan plan = LoadOrder::plan(m_Installed, m_Runtime, m_Preferences);
        // Off first, the last started first, so that what one needs goes after it. A mod
        // that a loaded mod names, even as optional, may hold its code, and stays.
        for (std::size_t index = m_Started.size(); index-- > 0;)
        {
            const InstalledMod& mod = m_Started[index]->Package;
            if (!mod.Info.Reloadable || (LoadOrder::loads(plan, mod.Info.UUID) && active(mod)))
            {
                continue;
            }
            const bool named = std::ranges::any_of(m_Started, [&](const std::unique_ptr<LoadedMod>& other)
            {
                return &other->Package != &mod && std::ranges::any_of(other->Package.Info.Dependencies, [&](const Dependency& dependency)
                {
                    return names(dependency.Reference, mod);
                });
            });
            if (!named)
            {
                stopLive(index);
            }
        }
        // A reloadable mod that failed is tried again once turned off and on.
        for (const auto& [uuid, mod] : m_Installed)
        {
            if (mod.Info.Reloadable && !LoadOrder::loads(plan, uuid))
            {
                m_Failed.erase(uuid);
            }
        }
        // In the plan's order, so that what one needs has started before it.
        for (const InstalledMod* mod : plan.Order)
        {
            const std::string& uuid = mod->Info.UUID;
            if (!mod->Info.Reloadable || !active(*mod) || m_Loaded.contains(uuid) || m_Failed.contains(uuid))
            {
                continue;
            }
            if (closing(uuid))
            {
                m_Retry = m_Retry || std::ranges::any_of(m_Unloads, [&](const std::unique_ptr<Unload>& unload)
                {
                    return unload->UUID == uuid && unload->Result == Unload::State::Pending;
                });
                continue;
            }
            const bool ready = std::ranges::all_of(mod->Info.Dependencies, [&](const Dependency& dependency)
            {
                return dependency.Optional || started(dependency.Reference);
            });
            if (!ready)
            {
                continue;
            }
            if (startMod(*mod))
            {
                m_Loaded.insert(uuid);
            }
            else
            {
                m_Failed.insert(uuid);
            }
        }
    }

    void ModManager::stopLive(std::size_t index)
    {
        std::unique_ptr<LoadedMod> mod = std::move(m_Started[index]);
        m_Started.erase(m_Started.begin() + static_cast<std::ptrdiff_t>(index));
        const InstalledMod& package = mod->Package;
        m_Loaded.erase(package.Info.UUID);
        mod->Module->Stop();
        mod->Hooks.reset();
        Logger::info("mods: stopped {} {}", package.Info.Name, package.Info.VersionText);
        closeLater(std::move(mod));
    }

    void ModManager::closeLater(std::unique_ptr<LoadedMod> mod)
    {
        std::vector<std::shared_ptr<const void>> services = m_Services.withdraw(mod.get());
        m_Symbols.withdraw(mod.get());
        auto unload = std::make_unique<Unload>();
        unload->UUID = mod->Package.Info.UUID;
        Unload& state = *unload;
        bjit::HookManager& hooks = m_Runner.Recompiler->hookManager();
        // Its context and the rest go there too, after the wait, as its hooks may still use
        // them on other threads.
        unload->Worker = std::jthread([&state, &hooks, &revision = m_Revision, mod = std::move(mod), services = std::move(services)]() mutable
        {
            using namespace std::chrono_literals;
            const std::string name = std::format("{} {}", mod->Package.Info.Name, mod->Package.Info.VersionText);
            platform::SharedLibrary library = std::move(*mod->Library);
            // The title's threads leave its hooks within a frame, unless one of them is in a
            // hook that wraps a long call.
            const bool left = hooks.waitForHooks(5s);
            const bool held = std::ranges::any_of(services, [](const std::shared_ptr<const void>& service)
            {
                return service.use_count() > 1;
            });
            services.clear();
            if (!left)
            {
                // A thread may still use its context in a hook: kept with the library.
                (void)mod.release();
            }
            mod.reset();
            if (!left || held)
            {
                library.keep();
                Logger::warn("mods: {} library kept loaded: {}", name, !left ? "thread still in hooks" : "services still held");
                state.Result = Unload::State::Kept;
                revision.fetch_add(1, std::memory_order_release);
                return;
            }
            if (!library.unload())
            {
                Logger::warn("mods: {} library kept loaded: unload refused by the system", name);
                state.Result = Unload::State::Kept;
                revision.fetch_add(1, std::memory_order_release);
                return;
            }
            Logger::info("mods: {} library closed", name);
            state.Result = Unload::State::Closed;
            revision.fetch_add(1, std::memory_order_release);
        });
        m_Unloads.push_back(std::move(unload));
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
        m_Revision.fetch_add(1, std::memory_order_release);
    }

    bool ModManager::startMod(const InstalledMod& mod)
    {
        auto library = platform::SharedLibrary::open(mod.Library);
        if (!library)
        {
            Logger::error("mods: {} {} load failed: {}", mod.Info.Name, mod.Info.VersionText, library.error());
            return false;
        }
        const auto query = library->function<QueryMod>(QueryModSymbol);
        const ModModule* module = query ? query(ModABIVersion) : nullptr;
        if (!module || !module->compatible())
        {
            Logger::error("mods: {} {}: no BlackoutQueryMod for mod API {}", mod.Info.Name, mod.Info.VersionText, ModABIVersion);
            return false;
        }
        // From Start on, its hooks and services may run from the library: kept until the
        // process exits, or closed once a reloadable mod has stopped.
        auto loaded = std::make_unique<LoadedMod>();
        if (mod.Info.Reloadable)
        {
            loaded->Library = std::move(*library);
        }
        else
        {
            library->keep();
        }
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
            Logger::error("mods: {} {} start failed", mod.Info.Name, mod.Info.VersionText);
            loaded->Hooks.reset();
            if (loaded->Library)
            {
                // Closed as when it stops, so that it may start anew.
                closeLater(std::move(loaded));
                return false;
            }
            m_Services.withdraw(loaded.get());
            m_Symbols.withdraw(loaded.get());
            return false;
        }
        Logger::info("mods: started {} {}{}", mod.Info.Name, mod.Info.VersionText, mod.Bundled ? " (bundled)" : "");
        m_Started.push_back(std::move(loaded));
        return true;
    }
}
