#include <foundry/mods/ModManager.hpp>

#include <foundry/mods/LoadOrder.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <runner/platform/SharedLibrary.hpp>
#include <runner/runtime/RuntimePackage.hpp>

#include <cstring>
#include <foundry/Logger.hpp>
#include <foundry/Package.hpp>
#include <limits>
#include <runner/package/Input.hpp>

#include <bjit/hook/Manager.hpp>
#include <foundry/host/Presentation.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <format>
#include <map>
#include <ranges>
#include <set>
#include <string>
#include <utility>

namespace foundry::mods
{
    namespace
    {
        /// File access rooted at one installed mod. The context outlives this table.
        struct PackageAccess
        {
            std::u8string Data; ///< Stable UTF-8 path through module destruction.
            Package Table;      ///< Borrowed by the module.

            /// @param context Installed roots and UUID.
            explicit PackageAccess(ModContext& context) :
                Data(context.DataDirectory.u8string()),
                Table{ &context.Directory, context.Self.UUID.data(), reinterpret_cast<const char*>(Data.c_str()), Load }
            {
            }

            /// @param owner Installed package root.
            /// @param name Relative UTF-8 file.
            /// @param target Caller-owned destination.
            /// @param allocate Synchronous storage request.
            /// @return One for a complete read.
            static std::uint32_t Load(void* owner, const char* name, void* target, Package::Allocate allocate) noexcept
            {
                if (!name || !*name || !allocate)
                    return 0;
                try
                {
                    const std::string_view bytes(name);
                    if (bytes.find_first_of(":\\") != std::string_view::npos)
                        return 0;
                    std::u8string text(bytes.size(), u8'\0');
                    std::memcpy(text.data(), bytes.data(), bytes.size());
                    const std::filesystem::path relative(text);
                    if (relative.has_root_path() || std::ranges::contains(relative, ".."))
                        return 0;
                    const auto file = *static_cast<const runner::package::Path*>(owner) / relative;
                    if (!file.IsFile())
                        return 0;
                    const auto size = file.GetSize();
                    runner::package::Input stream(file);
                    if (!stream || size > std::numeric_limits<std::streamsize>::max())
                        return 0;
                    if (!size)
                        return 1;
                    auto* output = static_cast<char*>(allocate(target, size));
                    return output && stream.read(output, static_cast<std::streamsize>(size));
                }
                catch (...)
                {
                    return 0;
                }
            }
        };
    }

    ModManager::ModManager(host::Context& session, std::filesystem::path modsFolder, Manifest ownManifest, GSymbolTable& symbolTable, std::function<void(ModSession&, ModContext&)> configure) :
        hostContext(session),
        mods(std::move(modsFolder)),
        runtime(std::move(ownManifest)),
        symbols(symbolTable),
        configureServices(std::move(configure))
    {
    }

    namespace
    {
        /// Checks both supported dependency identities.
        ///
        /// @param reference Dependency key.
        /// @param mod Installation to compare.
        /// @return True for the package UUID or its nonempty named ID.
        bool Names(const std::string& reference, const InstalledMod& mod)
        {
            return reference == mod.Info.UUID || (!mod.Info.ID.empty() && reference == mod.Info.ID);
        }
    }

    ModManager::~ModManager()
    {
        // The libraries closing go first; the title has stopped, so their waits end at once.
        for (auto& unload : unloads)
        {
            if (unload->Worker.joinable())
                unload->Worker.join();
            if (auto& retiring = unload->Retiring)
            {
                retiring->Session->Stop();
                retiring->Library->Keep();
            }
        }
        unloads.clear();
        for (const std::unique_ptr<LoadedMod>& mod : started | std::views::reverse)
        {
            mod->Hooks->Close();
            mod->Session->Stop();
            mod->Hooks.reset();
            // bJIT keeps the functions of the hooks it removed until it goes, after this.
            if (mod->Library)
            {
                mod->Library->Keep();
            }
        }
    }

    void ModManager::Start(const runner::package::Path& runtimeFolder)
    {
        runtimeBundled = runtimeFolder.GetSource().parent_path() == mods / "bundled";
        Start();
    }

    void ModManager::Start()
    {
        preferences = ModPreferences::Load(mods);
        installed = ModDiscovery::Find(mods, runtime);
        const std::map<std::string, InstalledMod>& installedMods = installed;
        std::set<std::string>& failedMods = failed;
        const LoadPlan plan = LoadOrder::Plan(installedMods, runtime, preferences);
        for (const auto& [uuid, problem] : plan.Problems)
        {
            const InstalledMod& mod = installedMods.at(uuid);
            Logger::Warn("mods: {} {} skipped: {}", mod.Info.Name, mod.Info.VersionText, problem);
        }
        std::string order;
        for (const InstalledMod* mod : plan.Order)
        {
            order += std::format("{}{} {}", order.empty() ? "" : ", ", mod->Info.Name, mod->Info.VersionText);
        }
        Logger::Info("mods: load order {}", order.empty() ? "empty" : order);
        for (const InstalledMod* mod : plan.Order)
        {
            // A reloadable mod whose activation waits starts as the game gets there.
            if (!IsActive(*mod))
            {
                Logger::Info("mods: {} {} deferred until {}", mod->Info.Name, mod->Info.VersionText, mod->Info.Activation == ModActivation::Gameplay ? "gameplay" : "front end");
                continue;
            }
            // A mod whose dependency did not start does not start either. A reloadable one
            // starts once it has.
            const auto missing = std::ranges::find_if(mod->Info.Dependencies, [&](const Dependency& dependency)
            {
                return !dependency.Optional && !IsStarted(dependency.Reference);
            });
            if (missing != mod->Info.Dependencies.end())
            {
                if (!mod->Info.Reloadable)
                {
                    Logger::Warn("mods: {} {} skipped: dependency {} not started", mod->Info.Name, mod->Info.VersionText, missing->Reference);
                    failedMods.insert(mod->Info.UUID);
                }
                continue;
            }
            if (!StartMod(*mod))
            {
                failedMods.insert(mod->Info.UUID);
                continue;
            }
            loaded.insert(mod->Info.UUID);
        }
    }

    bool ModManager::IsActive(const InstalledMod& mod) const
    {
        if (mod.Info.Activation == ModActivation::Always || AlwaysActive(mod))
        {
            return true;
        }
        return (mod.Info.Activation == ModActivation::Gameplay) == gameplay;
    }

    bool ModManager::AlwaysActive(const InstalledMod& mod) const
    {
        // Always active, or needed by one that is, at any depth.
        std::vector<const InstalledMod*> pending;
        for (const auto& [uuid, other] : installed)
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
                const auto needed = std::ranges::find_if(installed, [&](const auto& other)
                {
                    return Names(dependency.Reference, other.second);
                });
                if (!dependency.Optional && needed != installed.end())
                {
                    pending.push_back(&needed->second);
                }
            }
        }
        return false;
    }

    void ModManager::Update(bool inGameplay)
    {
        bool retired = false;
        for (auto& unload : unloads)
        {
            if (unload->Retiring && unload->Drained.load(std::memory_order_acquire))
            {
                FinishUnload(*unload);
                retired = true;
            }
        }
        const bool changed = inGameplay != gameplay && std::ranges::any_of(installed, [](const auto& entry)
        {
            return entry.second.Info.Activation != ModActivation::Always;
        });
        gameplay = inGameplay;
        const bool closed = retry && std::ranges::any_of(unloads, [](const std::unique_ptr<Unload>& unload)
        {
            return unload->Result == Unload::State::Closed;
        });
        if (changed || closed || retired)
        {
            ApplyLive();
            revision.fetch_add(1, std::memory_order_release);
        }
    }

    std::string ModManager::Blocker(const std::string& uuid, const LoadPlan& plan) const
    {
        const InstalledMod& needed = installed.at(uuid);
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

    const runner::package::Path& ModManager::GetRuntimeDirectory() const noexcept
    {
        return hostContext.Runner.Startup.Package.Directory;
    }

    std::vector<const Manifest*> ModManager::GetLoadedManifests() const
    {
        std::vector<const Manifest*> result;
        result.reserve(started.size());
        for (const auto& mod : started)
            result.push_back(&mod->Package.Info);
        return result;
    }

    std::vector<ModEntry> ModManager::GetEntries() const
    {
        const LoadPlan plan = LoadOrder::Plan(installed, runtime, preferences);
        std::vector<ModEntry> entries;
        for (const auto& [uuid, mod] : installed)
        {
            ModEntry& entry = entries.emplace_back();
            entry.Package = mod;
            entry.Enabled = mod.Info.AlwaysActive || preferences.IsEnabled(uuid, mod.Info.DefaultEnabled);
            entry.Loaded = loaded.contains(uuid);
            const bool loads = LoadOrder::Loads(plan, uuid);
            entry.Reloadable = mod.Info.Reloadable;
            const bool unloading = std::ranges::any_of(unloads, [&](const std::unique_ptr<Unload>& unload)
            {
                return unload->UUID == uuid && unload->Result == Unload::State::Pending;
            });
            // A reloadable mod whose dependency loads at the next run waits for it, as it
            // starts once that has, rather than for a restart of its own.
            const bool pending = mod.Info.Reloadable && loads && !entry.Loaded && !failed.contains(uuid) && !IsClosing(uuid);
            // One whose activation waits starts as the game gets there, without a restart.
            const bool inactive = pending && !IsActive(mod);
            std::string waiting;
            if (pending && !inactive)
            {
                for (const Dependency& dependency : mod.Info.Dependencies)
                {
                    if (dependency.Optional || IsStarted(dependency.Reference))
                    {
                        continue;
                    }
                    const auto needed = std::ranges::find_if(installed, [&](const auto& other)
                    {
                        return Names(dependency.Reference, other.second);
                    });
                    waiting = needed != installed.end() ? needed->second.Info.Name : dependency.Reference;
                    break;
                }
            }
            entry.PendingRestart = loads != entry.Loaded && !(loads && failed.contains(uuid)) && waiting.empty() && !inactive && !unloading;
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
                if (entry.Loaded)
                {
                    entry.Status = "Enabled";
                }
                else
                {
                    entry.Status = loads ? "Load failed" : "Disabled";
                }
            }
            if (loads)
            {
                entry.Blocker = Blocker(uuid, plan);
            }
            for (const Dependency& dependency : mod.Info.Dependencies)
            {
                const auto named = std::ranges::find_if(installed, [&](const auto& other)
                {
                    return other.first == dependency.Reference || other.second.Info.ID == dependency.Reference;
                });
                std::string name = dependency.Reference;
                if (named != installed.end())
                {
                    name = named->second.Info.Name;
                }
                else if (dependency.Reference == runtime.ID || dependency.Reference == runtime.UUID)
                {
                    name = runtime.Name;
                }
                entry.Dependencies.push_back(std::format("{} {}{}", name, dependency.Versions.GetText(), dependency.Optional ? " (optional)" : ""));
            }
        }
        std::ranges::stable_sort(entries, {}, [](const ModEntry& entry)
        {
            return entry.Package.Info.Name;
        });
        return entries;
    }

    bool ModManager::SetEnabled(const std::string& uuid, bool on)
    {
        const auto found = installed.find(uuid);
        if (found == installed.end())
        {
            return false;
        }
        // Its library opened again while the last is still there would keep its state.
        if (on && std::ranges::any_of(unloads, [&](const std::unique_ptr<Unload>& unload)
        {
            return unload->UUID == uuid && unload->Result == Unload::State::Pending;
        }))
        {
            return false;
        }
        ModPreferences chosen = preferences;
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
                chosen.SetEnabled(mod->Info.UUID, true);
                for (const Dependency& dependency : mod->Info.Dependencies)
                {
                    const auto needed = std::ranges::find_if(installed, [&](const auto& other)
                    {
                        return other.first == dependency.Reference || other.second.Info.ID == dependency.Reference;
                    });
                    if (!dependency.Optional && needed != installed.end())
                    {
                        pending.push_back(&needed->second);
                    }
                }
            }
        }
        else
        {
            if (found->second.Info.AlwaysActive || !Blocker(uuid, LoadOrder::Plan(installed, runtime, preferences)).empty())
            {
                return false;
            }
            chosen.SetEnabled(uuid, false);
        }
        if (chosen == preferences)
        {
            return true;
        }
        if (!chosen.Save(mods))
        {
            return false;
        }
        preferences = std::move(chosen);
        ApplyLive();
        revision.fetch_add(1, std::memory_order_release);
        return true;
    }

    std::optional<std::string> ModManager::GetHookOwner(bjit::hook::ID id) const
    {
        for (const auto& mod : started)
        {
            if (mod->Hooks && mod->Hooks->Owns(id))
            {
                return std::string(mod->Context->ID);
            }
        }
        return std::nullopt;
    }

    bool ModManager::SetHookEnabled(bjit::hook::ID id, bool enabled)
    {
        return GetHookOwner(id) && hostContext.Runner.Machine->GetHookManager().SetEnabled(id, enabled);
    }

    bool ModManager::IsStarted(const std::string& reference) const
    {
        return reference == runtime.ID || reference == runtime.UUID || std::ranges::any_of(started, [&](const std::unique_ptr<LoadedMod>& mod)
        {
            return Names(reference, mod->Package);
        });
    }

    bool ModManager::IsClosing(const std::string& uuid) const
    {
        return std::ranges::any_of(unloads, [&](const std::unique_ptr<Unload>& unload)
        {
            return unload->UUID == uuid && unload->Result != Unload::State::Closed;
        });
    }

    void ModManager::ApplyLive()
    {
        std::erase_if(unloads, [](const std::unique_ptr<Unload>& unload)
        {
            return unload->Result == Unload::State::Closed;
        });
        retry = false;
        const LoadPlan plan = LoadOrder::Plan(installed, runtime, preferences);
        // Off first, the last started first, so that what one needs goes after it. A mod
        // that a loaded mod names, even as optional, may hold its code, and stays.
        for (std::size_t index = started.size(); index-- > 0;)
        {
            const InstalledMod& mod = started[index]->Package;
            if (!mod.Info.Reloadable || (LoadOrder::Loads(plan, mod.Info.UUID) && IsActive(mod)))
            {
                continue;
            }
            const bool named = std::ranges::any_of(started, [&](const std::unique_ptr<LoadedMod>& other)
            {
                return &other->Package != &mod && std::ranges::any_of(other->Package.Info.Dependencies, [&](const Dependency& dependency)
                {
                    return Names(dependency.Reference, mod);
                });
            });
            const bool draining = std::ranges::any_of(unloads, [&](const auto& unload)
            {
                return unload->Retiring && std::ranges::any_of(unload->Retiring->Package.Info.Dependencies, [&](const Dependency& dependency)
                {
                    return Names(dependency.Reference, mod);
                });
            });
            if (!named && !draining)
            {
                StopLive(index);
            }
        }
        // A reloadable mod that failed is tried again once turned off and on.
        for (const auto& [uuid, mod] : installed)
        {
            if (mod.Info.Reloadable && !LoadOrder::Loads(plan, uuid))
            {
                failed.erase(uuid);
            }
        }
        // In the plan's order, so that what one needs has started before it.
        for (const InstalledMod* mod : plan.Order)
        {
            const std::string& uuid = mod->Info.UUID;
            if (!mod->Info.Reloadable || !IsActive(*mod) || loaded.contains(uuid) || failed.contains(uuid))
            {
                continue;
            }
            if (IsClosing(uuid))
            {
                retry = retry || std::ranges::any_of(unloads, [&](const std::unique_ptr<Unload>& unload)
                {
                    return unload->UUID == uuid && unload->Result == Unload::State::Pending;
                });
                continue;
            }
            const bool ready = std::ranges::all_of(mod->Info.Dependencies, [&](const Dependency& dependency)
            {
                return dependency.Optional || IsStarted(dependency.Reference);
            });
            if (!ready)
            {
                continue;
            }
            if (StartMod(*mod))
            {
                loaded.insert(uuid);
            }
            else
            {
                failed.insert(uuid);
            }
        }
    }

    void ModManager::StopLive(std::size_t index)
    {
        std::unique_ptr<LoadedMod> mod = std::move(started[index]);
        started.erase(started.begin() + static_cast<std::ptrdiff_t>(index));
        const InstalledMod& package = mod->Package;
        loaded.erase(package.Info.UUID);
        CloseLater(std::move(mod));
    }

    void ModManager::CloseLater(std::unique_ptr<LoadedMod> mod)
    {
        auto& state = *unloads.emplace_back(std::make_unique<Unload>());
        state.UUID = mod->Package.Info.UUID;
        state.Retiring = std::move(mod);
        const bool hooked = state.Retiring->Hooks->Close();
        state.Retiring->Session->Withdraw();
        if (!hooked)
        {
            FinishUnload(state);
            return;
        }
        // The title thread may itself be inside a hook. Keep the whole instance alive while waiting.
        state.Worker = std::jthread([&state, &hooks = hostContext.Runner.Machine->GetHookManager(), &revision = revision]
        {
            using namespace std::chrono_literals;
            if (hooks.WaitForHooks(5s))
                state.Drained.store(true, std::memory_order_release);
            else
            {
                Logger::Warn("mods: {} kept until shutdown: thread still in hooks", state.UUID);
                state.Result = Unload::State::Kept;
                revision.fetch_add(1, std::memory_order_release);
            }
        });
    }

    void ModManager::FinishUnload(Unload& unload)
    {
        auto mod = std::move(unload.Retiring);
        mod->Session->Stop();
        const auto name = std::format("{} {}", mod->Package.Info.Name, mod->Package.Info.VersionText);
        auto library = std::move(*mod->Library);
        mod.reset();
        Logger::Info("mods: stopped {}", name);
        unload.Worker = std::jthread([&unload, &revision = revision, name, library = std::move(library)]() mutable
        {
            if (library.Unload())
            {
                Logger::Info("mods: {} library closed", name);
                unload.Result = Unload::State::Closed;
            }
            else
            {
                Logger::Warn("mods: {} library kept loaded: unload refused by system", name);
                unload.Result = Unload::State::Kept;
            }
            revision.fetch_add(1, std::memory_order_release);
        });
    }

    bool ModManager::RequestRestart() const
    {
        if (!hostContext.Presentation)
        {
            return false;
        }
        hostContext.Presentation->RequestRestart();
        return true;
    }

    bool ModManager::IsRestartPending() const
    {
        return imported || std::ranges::any_of(GetEntries(), &ModEntry::PendingRestart);
    }

    void ModManager::Installed()
    {
        preferences = ModPreferences::Load(mods);
        installed = ModDiscovery::Find(mods, runtime);
        imported = true;
        revision.fetch_add(1, std::memory_order_release);
    }

    bool ModManager::StartMod(const InstalledMod& mod)
    {
        // A disabled non-reloadable package can still hold its namespace until restart.
        for (const auto& running : started)
        {
            if (running->Package.Info.Namespace == mod.Info.Namespace)
            {
                Logger::Error("mods: {} namespace {} still owned by {}", mod.Info.ID, mod.Info.Namespace, running->Package.Info.ID);
                return false;
            }
        }
        const auto begin = std::chrono::steady_clock::now();
        Logger::Info("mods: loading {} {} from {}", mod.Info.Name, mod.Info.VersionText, mod.Library.GetName().string());
        auto library = runner::platform::SharedLibrary::OpenPackage(mod.Library);
        if (!library)
        {
            Logger::Error("mods: {} {} load failed: {}", mod.Info.Name, mod.Info.VersionText, library.error());
            return false;
        }
        const auto query = library->FindFunction<QueryMod>(QueryModSymbol);
        const ModModule* module = query && ModABIVersion.Supports(mod.Info.APIVersion) ? query(mod.Info.APIVersion.Pack()) : nullptr;
        if (!module || !module->IsCompatible() || module->Version != mod.Info.APIVersion)
        {
            Logger::Error("mods: {} {}: no FoundryQueryMod for mod API {}", mod.Info.Name, mod.Info.VersionText, mod.Info.APIVersion.ToString());
            return false;
        }
        if (module->Namespace != mod.Info.Namespace)
        {
            Logger::Error("mods: {} library namespace '{}' differs from manifest '{}'", mod.Info.ID, module->Namespace, mod.Info.Namespace);
            return false;
        }
        // From Start on, its hooks may run from the library: kept until the
        // process exits, or closed once a reloadable mod has stopped.
        auto starting = std::make_unique<LoadedMod>();
        if (mod.Info.Reloadable)
        {
            starting->Library = std::move(*library);
        }
        else
        {
            library->Keep();
        }
        starting->Package = mod;
        starting->Hooks = std::make_unique<hooks::OwnedHookGroup>(*hostContext.Runner.Machine);
        const std::string& name = starting->Package.Info.ID.empty() ? starting->Package.Info.UUID : starting->Package.Info.ID;
        std::filesystem::path data = mods / "data" / name;
        std::error_code error;
        std::filesystem::create_directories(data, error);
        const ModIdentity identity = { name, starting->Package.Info.UUID, starting->Package.Info.Namespace };
        starting->Context = std::make_unique<ModContext>(ModContext{ hostContext.Runner, hostContext, name, starting->Package.Directory, std::move(data), symbols, *starting->Hooks, identity });
        starting->Session = std::make_unique<ModSession>(name, starting->Package.Info.Namespace);
        auto& session = *starting->Session;
        auto files = std::make_shared<PackageAccess>(*starting->Context);
        session.Provide(std::shared_ptr<Package>(files, &files->Table));
        session.Provide(std::make_shared<Native>(starting->Context.get()));
        if (configureServices)
            configureServices(session, *starting->Context);
        for (const auto& provider : started)
        {
            const bool dependency = std::ranges::any_of(mod.Info.Dependencies, [&](const Dependency& requirement)
            {
                return Names(requirement.Reference, provider->Package) && requirement.Versions.Matches(provider->Package.Info.Version);
            });
            if (dependency)
                session.Import(*provider->Session);
        }
        const bool running = session.Start(*module);
        if (!running)
        {
            Logger::Error("mods: {} {} start failed", mod.Info.Name, mod.Info.VersionText);
            if (starting->Library)
                CloseLater(std::move(starting));
            else
            {
                starting->Hooks->Close();
                session.Stop();
            }
            return false;
        }
        const auto took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        Logger::Info("mods: started {} {}{}, {} hooks, {:.1f} ms", mod.Info.Name, mod.Info.VersionText, mod.Bundled ? " (bundled)" : "", starting->Hooks->GetCount(), took);
        started.push_back(std::move(starting));
        return true;
    }
}
