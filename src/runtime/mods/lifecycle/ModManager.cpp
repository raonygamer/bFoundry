#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define BLACK_MOD_HOST
#include "runtime/mods/lifecycle/ModManager.hpp"
#include "runtime/Baseline.hpp"
#include "runtime/mods/callbacks/GuestCallbacks.hpp"
#include "runtime/mods/callbacks/GuestDispatchHook.hpp"
#include "runtime/mods/callbacks/RawCallbackEntries.hpp"
#include "runtime/mods/compat/LegacyAPI.hpp"
#include "runtime/mods/hooks/HookRegistry.hpp"
#include "runtime/mods/import/PackageImporter.hpp"
#include "runtime/mods/lifecycle/ActivationPolicy.hpp"
#include "runtime/mods/lifecycle/ModPreferences.hpp"
#include "runtime/mods/manifest/DependencyOrder.hpp"
#include "runtime/mods/manifest/ModDiscovery.hpp"
#include "runtime/mods/manifest/ModIndex.hpp"
#include "runtime/mods/symbols/SymbolRegistry.hpp"
#include <algorithm>
#include <format>
#include <mutex>
#include <windows.h>

#include <atomic>
#include <blackout/MenuSurface.hpp>
#include <blackout/PointerInput.hpp>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>

namespace mods
{
    namespace
    {
        namespace fs = std::filesystem;

        struct Patch
        {
            uint32_t Address;
            std::vector<uint8_t> Before, After;
        };

        struct Module
        {
            HMODULE Library{};
            blackout::EventFunction Event{};
            blackout::UnloadFunction Unload{};
            std::vector<std::shared_ptr<Module>> Dependencies;

            ~Module()
            {
                if (Library)
                    FreeLibrary(Library);
            }
        };

        struct Mod
        {
            Manifest Info;
            fs::path Directory;
            bool Bundled{};
            std::u8string UTF8;
            std::atomic<bool> Loaded{}, Enabled{};
            bool Failed{}, Retiring{};
            std::string Status = "Disabled";
            blackout::ModAPI API{};
            std::shared_ptr<Module> Code;
            std::map<blackout::Handle, void*> Hooks;
            std::map<blackout::Handle, uint32_t> Callbacks;
            std::map<blackout::Handle, Patch> Patches;

            struct Registration
            {
                std::shared_ptr<const void> Provider;
                void* Value;
                void (*Release)(void*);
            };

            std::map<blackout::Handle, Registration> Registrations;
        };

        std::map<std::string, Mod> s_Mods;
        BlackModApi s_LegacyAPI{};
        LoadPlan s_Plan;
        ModIndex s_Index;
        ActivationPolicy s_Activation;
        ModPreferences s_Preferences;
        thread_local Mod* s_Caller{};
        blackout::Handle s_NextHandle = 1;
        std::recursive_mutex s_Lifecycle;
        const blackout::RuntimeHost* s_Host{};
        fs::path s_ModsDirectory;
        SymbolRegistry s_Registry;
        blackout::EventInfo s_Context{ blackout::Event::Frame, false, true, -1, nullptr };
        bool s_Ready{}, s_Shutdown{}, s_Dirty = true;

        struct CallerScope
        {
            Mod* Previous;

            explicit CallerScope(Mod& mod) :
                Previous(std::exchange(s_Caller, &mod))
            {
            }

            ~CallerScope()
            {
                s_Caller = Previous;
            }
        };

        const char* loadedVersion(const char* uuid)
        {
            if (!uuid)
                return nullptr;
            std::string id(uuid);
            for (auto& c : id)
                if (c >= 'A' && c <= 'F')
                    c += 'a' - 'A';
            auto it = s_Mods.find(s_Index.resolve(id));
            if (it == s_Mods.end() || !it->second.Loaded)
                return nullptr;
            return it->second.Info.VersionText.c_str();
        }

        bool authorized(void* owner)
        {
            return s_Caller && s_Caller == owner && !s_Caller->Retiring;
        }

        blackout::Handle registerSymbol(void* owner, const char* name, const char* mangledName, uint32_t address)
        {
            if (!authorized(owner))
                return 0;
            auto handle = s_NextHandle++;
            return s_Registry.registerAlias(owner, handle, name, mangledName, address) ? handle : 0;
        }

        blackout::Handle registerFunctionAlias(void* owner, const char* alias, const char* targetName)
        {
            auto target = s_Registry.find(targetName);
            return target && target->IsFunction ? registerSymbol(owner, alias, nullptr, target->GuestAddress) : 0;
        }

        blackout::GuestFunction resolveCallable(uint32_t address)
        {
            if (auto fn = s_Registry.resolve(address))
                return fn;
            return RawCallbackEntries::resolve(address);
        }

        bool invokeGuest(std::uint32_t address, const std::uint32_t* words, std::size_t count, blackout::GuestCallResult* result, const blackout::GuestRegisterArgument* registers, std::size_t registerCount)
        {
            if (GuestCallbacks::inRange(address))
                return GuestCallbacks::invoke(s_Host->Guest, address, words, count, result, registers, registerCount);
            return s_Host->Guest.Invoke(s_Registry.resolve(address), words, count, result, registers, registerCount);
        }

        blackout::Handle registerGuestCallback(void* owner, blackout::GuestCallbackLayout layout, blackout::GuestCallbackBody body, uint32_t* address)
        {
            if (!address)
                return 0;
            *address = 0;
            if (!authorized(owner) || !body || !GuestDispatchHook::install())
                return 0;
            const auto handle = s_NextHandle++;
            auto& callbacks = s_Caller->Callbacks;
            try
            {
                auto [it, inserted] = callbacks.try_emplace(handle, 0);
                if (!inserted)
                    return 0;
                *address = GuestCallbacks::add(layout, body, s_Caller->Code, s_Caller->Loaded);
                if (*address)
                {
                    it->second = *address;
                    return handle;
                }
            }
            catch (...)
            {
                *address = 0;
            }
            callbacks.erase(handle);
            return 0;
        }

        blackout::Handle addHook(void* owner, uint32_t address, GuestInterception interception, blackout::GuestFunction* original)
        {
            if (!authorized(owner))
                return 0;
            void* target = reinterpret_cast<void*>(s_Registry.resolve(address));
            if (!target)
                return 0;
            const auto handle = s_NextHandle++;
            s_Caller->Hooks.emplace(handle, target);
            if (installHook(target, interception, original, s_Caller->Code, &s_Caller->Loaded))
                return handle;
            s_Caller->Hooks.erase(handle);
            return 0;
        }

        blackout::Handle registerHook(void* owner, uint32_t address, blackout::GuestFunction replacement, blackout::GuestFunction* original)
        {
            return replacement && original ? addHook(owner, address, { replacement }, original) : 0;
        }

        blackout::Handle registerGuestProbe(void* owner, uint32_t address, blackout::GuestCondition condition, uint32_t alternate)
        {
            if (!authorized(owner) || !condition || (alternate && alternate == address))
                return 0;
            auto next = alternate ? s_Registry.resolve(alternate) : nullptr;
            if (alternate && !next)
                return 0;
            return addHook(owner, address, { nullptr, condition, next }, nullptr);
        }

        blackout::Handle patchGuest(void* owner, uint32_t address, const void* expected, const void* bytes, size_t size)
        {
            if (!authorized(owner) || !bytes || !s_Host->Guest.Accessible(address, size))
                return 0;
            for (auto& [id, mod] : s_Mods)
                for (auto& [handle, patch] : mod.Patches)
                    if (address < patch.Address + patch.After.size() && patch.Address < address + size)
                        return 0;
            auto dest = s_Host->Guest.Base + address;
            auto first = static_cast<const uint8_t*>(bytes);
            if (expected && std::memcmp(dest, expected, size))
                return 0;
            auto handle = s_NextHandle++;
            s_Caller->Patches.emplace(handle, Patch{ address, { dest, dest + size }, { first, first + size } });
            std::memmove(dest, bytes, size);
            return handle;
        }

        blackout::Handle trackRegistration(void* owner, const char* provider, void* value, void (*release)(void*))
        {
            if (!authorized(owner) || !provider || !value || !release)
                return 0;
            auto lease = s_Host->Services.Acquire(provider, owner);
            if (!lease.Interface)
                return 0;
            const auto handle = s_NextHandle++;
            s_Caller->Registrations.emplace(handle, Mod::Registration{ std::shared_ptr<const void>(lease.Interface, [lease](const void*)
            {
                s_Host->Services.Release(lease);
            }),
                                                                       value, release });
            return handle;
        }

        bool unregister(void* owner, blackout::Handle handle)
        {
            if (!s_Caller || owner != s_Caller)
                return false;
            auto& mod = *s_Caller;
            if (auto node = mod.Callbacks.extract(handle))
            {
                GuestCallbacks::remove(node.mapped());
                return true;
            }
            if (auto node = mod.Hooks.extract(handle))
            {
                removeHook(node.mapped());
                return true;
            }
            if (auto node = mod.Patches.extract(handle))
            {
                auto& patch = node.mapped();
                auto dest = s_Host->Guest.Base + patch.Address;
                if (s_Host->Guest.Accessible(patch.Address, patch.After.size()) && !std::memcmp(dest, patch.After.data(), patch.After.size()))
                    std::memcpy(dest, patch.Before.data(), patch.Before.size());
                return true;
            }
            if (auto registration = mod.Registrations.extract(handle))
            {
                const auto& item = registration.mapped();
                item.Release(item.Value);
                return true;
            }
            return s_Registry.remove(owner, handle);
        }

        bool publishService(void* owner, const char* name, const void* value)
        {
            if (!authorized(owner) || !name || !*name || !value)
                return false;
            return s_Host->Services.Publish(owner, [](const void* mod)
            {
                return static_cast<const Mod*>(mod)->Loaded.load();
            }, name, value, new std::shared_ptr<Module>(s_Caller->Code), [](void* token)
            {
                delete static_cast<std::shared_ptr<Module>*>(token);
            });
        }

        void send(Mod& mod, blackout::Event event, const char* id = nullptr)
        {
            if (!mod.Code || !mod.Code->Event)
                return;
            CallerScope scope(mod);
            auto info = s_Context;
            info.Type = event;
            info.ModID = id;
            try
            {
                mod.Code->Event(&info);
            }
            catch (...)
            {
                s_Host->Log(("event threw in " + mod.Info.Name).c_str());
                mod.Failed = true;
                s_Dirty = true;
            }
        }

        void broadcast(blackout::Event event, const char* id = nullptr)
        {
            for (const auto& key : s_Plan.Order)
            {
                auto& mod = s_Mods.at(key);
                if (mod.Loaded)
                    send(mod, event, id);
            }
        }

        void retire(Mod& mod)
        {
            mod.Retiring = true;
            bool wasLoaded = mod.Loaded.exchange(false);
            if (wasLoaded)
                send(mod, blackout::Event::BeforeDisable);
            s_Host->Services.Remove(&mod);
            s_Registry.removeOwner(&mod);
            CallerScope scope(mod);
            while (!mod.Registrations.empty()) unregister(&mod, mod.Registrations.begin()->first);
            while (!mod.Callbacks.empty()) unregister(&mod, mod.Callbacks.begin()->first);
            while (!mod.Hooks.empty()) unregister(&mod, mod.Hooks.begin()->first);
            mod.Status = "Unloading";
            if (wasLoaded)
                broadcast(blackout::Event::ModDisabled, mod.Info.UUID.c_str());
        }

        // Active hook invocations, rendering services and dependents retain the module.
        // Finalize on a later game Tick once every external lease has returned.
        bool finish(Mod& mod)
        {
            if (!mod.Retiring || mod.Code.use_count() != 1)
                return false;
            CallerScope scope(mod);
            if (mod.Code->Unload)
            {
                try
                {
                    mod.Code->Unload();
                }
                catch (...)
                {
                    s_Host->Log(("unload threw in " + mod.Info.Name).c_str());
                }
            }
            while (!mod.Patches.empty()) unregister(&mod, mod.Patches.begin()->first);
            mod.Code.reset();
            mod.Retiring = false;
            if (!mod.Failed)
                mod.Status = "Disabled";
            return true;
        }

        void initialize(Mod& mod)
        {
            auto file = mod.Directory / L"mod.dll";
            mod.Code = std::make_shared<Module>();
            if (mod.Info.IsRuntime)
                GetModuleHandleExW(0, file.c_str(), &mod.Code->Library);
            else
                mod.Code->Library = LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
            bool ok = false;
            if (auto dll = mod.Code->Library)
            {
                CallerScope scope(mod);
                try
                {
                    auto dir = reinterpret_cast<const char*>(mod.UTF8.c_str());
                    if (mod.Info.IsRuntime)
                    {
                        mod.Code->Event = runtime::Baseline::event;
                        mod.Code->Unload = runtime::Baseline::stop;
                        static constexpr blackout::GuestProbes s_Probes{ registerGuestProbe };
                        ok = mod.API.publishService(blackout::GuestProbesService, &s_Probes) && runtime::Baseline::start(mod.API, s_Probes);
                    }
                    else if (mod.Info.APIVersion == 1)
                    {
                        auto init = reinterpret_cast<decltype(&BlackModInit)>(GetProcAddress(dll, "BlackModInit"));
                        ok = init && init(&s_LegacyAPI, dir);
                    }
                    else
                    {
                        auto init = reinterpret_cast<blackout::LoadFunction>(GetProcAddress(dll, "BlackoutLoad"));
                        mod.Code->Event = reinterpret_cast<blackout::EventFunction>(GetProcAddress(dll, "BlackoutEvent"));
                        mod.Code->Unload = reinterpret_cast<blackout::UnloadFunction>(GetProcAddress(dll, "BlackoutUnload"));
                        ok = init && init(&mod.API, dir);
                    }
                }
                catch (...)
                {
                    s_Host->Log(("initialization threw in " + mod.Info.Name).c_str());
                }
            }
            if (!ok)
            {
                mod.Failed = true;
                retire(mod);
                mod.Status = "Load failed";
                s_Host->Log(("Failed initialization: " + mod.Info.Name).c_str());
                return;
            }
            for (const auto& dep : mod.Info.Dependencies)
                if (!dep.Optional)
                    mod.Code->Dependencies.push_back(s_Mods.at(dep.Reference).Code);
            mod.Loaded = true;
            s_Host->Log(std::format("loaded {} {} from {}", mod.Info.Name, mod.Info.VersionText, reinterpret_cast<const char*>(mod.UTF8.c_str())).c_str());
            s_Host->Services.Changed();
            mod.Status = "Enabled";
            send(mod, blackout::Event::Enabled);
            broadcast(blackout::Event::ModEnabled, mod.Info.UUID.c_str());
        }

        std::string disableBlocker(const std::string& id)
        {
            for (const auto& uuid : s_Plan.Order)
            {
                const auto& consumer = s_Mods.at(uuid);
                if (!consumer.Enabled && !consumer.Code)
                    continue;
                for (const auto& dependency : consumer.Info.Dependencies)
                    if (!dependency.Optional && dependency.Reference == id)
                        return consumer.Info.Name;
            }
            if (s_Host->Services.HasClient(&s_Mods.at(id)))
                return "a running mod";
            return {};
        }

        void reconcile()
        {
            std::set<std::string> wanted;
            for (const auto& id : s_Plan.Order)
            {
                auto& mod = s_Mods.at(id);
                if (!s_Activation.effective(id, mod.Enabled) || mod.Failed || s_Shutdown)
                    continue;
                if (!s_Activation.alwaysActive(id) && ((mod.Info.Activation == "gameplay" && !s_Context.Gameplay) ||
                                                       (mod.Info.Activation == "frontend" && s_Context.Gameplay)))
                {
                    if (!mod.Code)
                        mod.Status = "Waiting for " + mod.Info.Activation;
                    continue;
                }
                auto missing = std::ranges::find_if(mod.Info.Dependencies, [&](const auto& d)
                {
                    return !d.Optional && !wanted.contains(d.Reference);
                });
                if (missing != mod.Info.Dependencies.end())
                {
                    if (!mod.Code)
                        mod.Status = "Requires " + s_Mods.at(missing->Reference).Info.Name;
                    continue;
                }
                wanted.insert(id);
            }
            for (auto i = s_Plan.Order.rbegin(); i != s_Plan.Order.rend(); ++i)
            {
                auto& mod = s_Mods.at(*i);
                if (mod.Loaded && !wanted.contains(*i))
                    retire(mod);
                if (finish(mod) || mod.Retiring)
                    s_Dirty = true;
            }
            for (const auto& id : s_Plan.Order)
            {
                auto& mod = s_Mods.at(id);
                if (!wanted.contains(id) || mod.Code)
                    continue;
                if (std::ranges::any_of(mod.Info.Dependencies, [&](const auto& d)
                {
                    return !d.Optional && !s_Mods.at(d.Reference).Loaded;
                }))
                {
                    mod.Status = "Waiting for dependency";
                    continue;
                }
                initialize(mod);
                s_Dirty = true;
            }
        }
    }

    const blackout::RuntimeHost& host()
    {
        return *s_Host;
    }

    const fs::path& modsDirectory()
    {
        return s_ModsDirectory;
    }

    fs::path dataDirectory(const blackout::ModAPI* api)
    {
        for (const auto& [uuid, mod] : s_Mods)
            if (&mod.API == api)
                return s_ModsDirectory.parent_path() / "data" / "mods" / (mod.Info.ID.empty() || s_Index.ambiguous(mod.Info.ID) ? uuid : mod.Info.ID);
        return {};
    }

    fs::path preferencePath(const blackout::ModAPI* api)
    {
        // Module descriptors and their identities are fixed before the first BlackoutLoad.
        for (const auto& [uuid, mod] : s_Mods)
            if (&mod.API == api)
            {
                const auto dest = dataDirectory(api) / "preferences.json";
                const auto old = s_ModsDirectory.parent_path() / "preferences" / (uuid + ".json");
                std::error_code ec;
                if (!fs::exists(dest, ec) && fs::exists(old, ec))
                {
                    fs::create_directories(dest.parent_path(), ec);
                    // Linking publishes a complete old document atomically; subsequent saves replace the new path.
                    fs::create_hard_link(old, dest, ec);
                    if (ec && fs::exists(dest))
                        ec.clear();
                    if (ec)
                        return old;
                }
                return dest;
            }
        return {};
    }

    bool start(const blackout::RuntimeHost* host, const char* directory, const char* ownDirectory)
    {
        std::lock_guard lock(s_Lifecycle);
        if (s_Host || !host || (host->Version != blackout::RuntimeABIVersion && host->Version != 2) || host->Size < offsetof(blackout::RuntimeHost, ExposeGuestEntry) || !directory || !ownDirectory)
            return false;
        s_Host = host;
        try
        {
            const auto root = s_ModsDirectory = fs::u8path(directory);
            const auto self = fs::u8path(ownDirectory);
            std::set<std::string> bundles;
            std::string runtime;
            if (!s_Preferences.load(root))
                host->Log("Cannot read mod activation preferences. Using manifest defaults.");
            std::map<std::string, const Manifest*> available;
            auto packages = ModDiscovery::discover(root / "bundled", root, [](const fs::path& path, const std::string& error)
            {
                s_Host->Log(std::format("{}: {}", reinterpret_cast<const char*>(path.u8string().c_str()), error).c_str());
            }, s_Preferences.versions(), self);
            for (auto& [uuid, package] : packages)
            {
                if (package.Info.IsRuntime && package.Directory == self)
                {
                    runtime = uuid;
                    package.Info.AlwaysActive = true;
                }
                if (package.Baseline)
                    bundles.insert(uuid);
                s_Index.add(package.Info);
                auto& mod = s_Mods[uuid];
                mod.Info = std::move(package.Info);
                mod.Directory = std::move(package.Directory);
                mod.Bundled = mod.Directory.parent_path() != root;
                mod.UTF8 = mod.Directory.u8string();
                s_Preferences.rememberLegacy(uuid);
                mod.Enabled = mod.Info.AlwaysActive || s_Preferences.requested(uuid, mod.Info.DefaultEnabled);
                if (!package.Error.empty())
                {
                    mod.Status = std::move(package.Error);
                    mod.Failed = true;
                    continue;
                }
                available.emplace(uuid, &mod.Info);
            }
            for (auto& [uuid, mod] : s_Mods)
            {
                try
                {
                    if (s_Index.ambiguous(mod.Info.ID))
                        throw std::runtime_error("Duplicate mod ID");
                    s_Index.resolveDependencies(mod.Info);
                }
                catch (const std::exception& error)
                {
                    mod.Status = error.what();
                    available.erase(uuid);
                }
            }
            if (runtime.empty())
                throw std::runtime_error("The selected runtime manifest is invalid");
            s_Registry.build(host->Guest);
            s_Plan = plan(available, runtime, bundles);
            const auto enabled = ActivationPolicy::selected(s_Plan, available, s_Preferences);
            s_Activation.initialize(s_Plan, available, enabled);
            for (const auto& id : s_Plan.Order)
                s_Mods.at(id).Enabled = enabled.contains(id) || s_Activation.alwaysActive(id);
            if (s_Preferences.needsMigration() && !s_Preferences.save({}, false))
                host->Log("Could not migrate mod activation preferences to mods/enabled.json.");
            for (auto& [id, reason] : s_Plan.Errors) s_Mods.at(id).Status = reason;
            s_LegacyAPI = { 1, sizeof(s_LegacyAPI), s_Host->Guest.ImageSHA1, s_Registry.legacySymbols().data(), s_Registry.legacySymbols().size(), [](const char* name)
            {
                return s_Registry.legacySymbol(name);
            }, loadedVersion, [](uint32_t address)
            {
                return s_Registry.resolve(address);
            }, s_Host->Guest.Read, [](uint32_t a, const void* e, const void* b, size_t n) -> int
            {
                return patchGuest(s_Caller, a, e, b, n) != 0;
            }, [](uint32_t a, BlackGuestFn f, BlackGuestFn* o) -> int
            {
                return registerHook(s_Caller, a, f, o) != 0;
            } };
            for (auto& [id, mod] : s_Mods)
            {
                mod.API = { blackout::APIVersion, sizeof(mod.API), s_Host->Guest.ImageSHA1, s_Registry.symbols().data(), s_Registry.symbols().size(),
                            [](const char* name)
                {
                    return s_Registry.find(name);
                }, [](uint32_t address)
                {
                    return resolveCallable(address);
                }, s_Host->Guest.Read, loadedVersion, s_Host->Guest.Base, &mod, registerHook, patchGuest, unregister, publishService, [](void* owner, bool enabled)
                {
                    if (authorized(owner))
                        setEnabled(s_Caller->Info.UUID, enabled);
                }, [](const char* name)
                {
                    return s_Host->Services.Acquire(name, s_Caller);
                }, [](blackout::ServiceLease lease)
                {
                    s_Host->Services.Release(lease);
                }, [](const char* message)
                {
                    if (message)
                        s_Host->Log(message);
                }, s_Host->Guest.Allocate, s_Host->Guest.Free, s_Host->Guest.Reallocate, [](uint32_t address, const uint32_t* words, size_t count, blackout::GuestCallResult* result)
                {
                    return invokeGuest(address, words, count, result, nullptr, 0);
                }, registerFunctionAlias, registerSymbol, mod.Info.ID.c_str(), reinterpret_cast<const char*>(mod.UTF8.c_str()), trackRegistration, [](uint32_t address, const uint32_t* words, size_t count, const blackout::GuestRegisterArgument* registers, size_t registerCount, blackout::GuestCallResult* result)
                {
                    return invokeGuest(address, words, count, result, registers, registerCount);
                }, registerGuestCallback };
            }
            s_Ready = true;
            reconcile();
            return s_Mods.at(runtime).Loaded;
        }
        catch (const std::exception& e)
        {
            host->Log(e.what());
            return false;
        }
    }

    ModPreferences importPreferences()
    {
        std::lock_guard lock(s_Lifecycle);
        return s_Preferences;
    }

    unsigned commitImport(PackageImport& package)
    {
        std::lock_guard lock(s_Lifecycle);
        return package.commit(s_Preferences);
    }

    bool setEnabled(const std::string& id, bool enabled)
    {
        std::lock_guard lock(s_Lifecycle);
        auto it = s_Mods.find(id);
        if (it == s_Mods.end() || !std::ranges::count(s_Plan.Order, id))
            return false;
        auto changes = enabled ? s_Activation.requiredFor(id) : std::set<std::string>{ id };
        if (!enabled && (s_Activation.alwaysActive(id) || !disableBlocker(id).empty()))
            return false;
        const bool suspend = !enabled && it->second.Enabled && !s_Activation.effective(id, false);
        if (suspend && !s_Host->Services.Suspend(&it->second))
            return false;
        if (!s_Preferences.save(changes, enabled))
        {
            if (suspend)
                s_Host->Services.Resume(&it->second);
            return false;
        }
        for (const auto& key : changes)
        {
            auto& mod = s_Mods.at(key);
            if (enabled)
                s_Host->Services.Resume(&mod);
            mod.Enabled = enabled;
            mod.Failed = false;
            if (!enabled && !mod.Code)
                mod.Status = "Disabled";
        }
        s_Dirty = true;
        return true;
    }

    bool pendingActivationChanges()
    {
        std::lock_guard lock(s_Lifecycle);
        return std::ranges::any_of(s_Mods, [](const auto& pair)
        {
            return s_Activation.effective(pair.first, pair.second.Enabled) != pair.second.Enabled;
        });
    }

    std::vector<ModInfo> list()
    {
        std::lock_guard lock(s_Lifecycle);
        std::vector<ModInfo> result;
        for (auto& [id, mod] : s_Mods)
        {
            auto& m = mod.Info;
            ModInfo row{ id, m.Name, m.VersionText, m.Author, m.Description, mod.Status, m.Activation, mod.Enabled, m.ID, {} };
            row.Bundled = mod.Bundled;
            row.AlwaysActive = m.AlwaysActive;
            row.RequiresRestart = m.RequiresRestart;
            if (mod.Enabled)
                row.DisableBlocker = disableBlocker(id);
            row.PendingRestart = s_Activation.effective(id, mod.Enabled) != mod.Enabled;
            if (row.PendingRestart)
                row.Status = mod.Enabled ? "Restart to enable" : "Restart to disable";
            for (auto& dep : m.Dependencies)
            {
                auto it = s_Mods.find(dep.Reference);
                row.Dependencies.push_back((it == s_Mods.end() ? dep.Reference : it->second.Info.Name) + " " + dep.Expression + (dep.Optional ? " (optional)" : ""));
            }
            result.push_back(std::move(row));
        }
        std::ranges::sort(result, {}, &ModInfo::Name);
        return result;
    }

    void tick(bool gameplay, bool focused, int level)
    {
        std::lock_guard lock(s_Lifecycle);
        if (!s_Ready || s_Shutdown)
            return;
        const auto old = s_Context;
        if (old.Level != level && old.Level >= 0)
            broadcast(blackout::Event::LevelLeft);
        if (old.Gameplay && !gameplay)
            broadcast(blackout::Event::GameplayLeft);
        s_Context = { blackout::Event::Frame, gameplay, focused, level, nullptr };
        if (std::exchange(s_Dirty, false) || gameplay != old.Gameplay)
            reconcile();
        if (gameplay && !old.Gameplay)
            broadcast(blackout::Event::GameplayEntered);
        if (level >= 0 && old.Level != level)
            broadcast(blackout::Event::LevelEntered);
        if (focused != old.Focused)
            broadcast(focused ? blackout::Event::FocusGained : blackout::Event::FocusLost);
        broadcast(blackout::Event::Frame);
    }

    void shutdown()
    {
        std::unique_lock lock(s_Lifecycle);
        if (!s_Ready || std::exchange(s_Shutdown, true))
            return;
        broadcast(blackout::Event::Shutdown);
        reconcile();
        lock.unlock();
    }
}
