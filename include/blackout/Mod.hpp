#pragma once

#include <blackout/GSymbolTable.hpp>
#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>
#include <blackout/Title.hpp>
#include <brunner/RunnerContext.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>

#if defined(_WIN32)
#define BLACKOUT_EXPORT extern "C" __declspec(dllexport)
#else
#define BLACKOUT_EXPORT extern "C" __attribute__((visibility("default")))
#endif

// A mod: a package in bRunner's mods folder that the runtime loads. Its mod.json names it
// ("id", a lowercase name, and "uuid"), gives its "version", its library for each system it
// is built for in "executables" ("linux", "windows"), the mod ABI it is built for in
// "api_version", and what it needs in "dependencies"; its build makes it from a mod.json.in
// through blackout_add_mod (cmake/BlackoutMod.cmake), which also hands the mod's code its id,
// version and the rest as BLACKOUT_MOD_ definitions. Its library is named after its id in
// PascalCase, libMyMod.so on Linux and MyMod.dll on Windows for my-mod, and exports
// BlackoutQueryMod, which the runtime calls with ModABIVersion.
//
// A mod may link against the libraries of the mods it depends on, and does link the
// runtime's, blackout-runtime, and bRunner's: they are loaded before it, in the order of
// its dependencies, so that the system's loader finds each already loaded by its name.
//
// A mod works on the game through what it is handed: it hooks the title's code through
// its HookGroup, finds what it works on by name in the symbol table, and calls and reads
// the title through GFunction, GPointer and GAllocator, and writes to bRunner's log through
// Logger, once its Start has called Mod::initialize(context). It reaches the runtime's parts
// through blackout::runtime(), and bRunner's through the context's. It builds against the
// runtime's, bRunner's and bJIT's headers and links their libraries through blackout::ModSDK.
namespace blackout
{
    // The manifest's "api_version" for this ABI.
    inline constexpr std::uint32_t ModABIVersion = 10;

    // What mods offer each other, by name: a name says which interface a service has, and
    // a new interface takes a new name, as "example.service.2". Thread-safe.
    class ServiceRegistry
    {
    public:
        virtual ~ServiceRegistry() = default;

        // Offers service under name, until the mod that offers it stops. False where the
        // name is taken.
        virtual bool publish(std::string_view name, std::shared_ptr<const void> service) = 0;

        // The service offered under name, or null. The service stays usable for as long as
        // it is held, though its mod may stop offering it.
        virtual std::shared_ptr<const void> find(std::string_view name) const = 0;

        template <typename Service>
        std::shared_ptr<const Service> find(std::string_view name) const
        {
            return std::static_pointer_cast<const Service>(find(name));
        }
    };

    // What a mod is started with. Valid until the mod stops.
    struct ModContext
    {
        brunner::RunnerContext& Runner;
        // The mod's manifest's "id".
        std::string_view ID;
        // The mod's package.
        std::filesystem::path Directory;
        // A folder for what the mod keeps between runs, made if missing.
        std::filesystem::path DataDirectory;
        ServiceRegistry& Services;
        // The game's symbols, which the runtime and the mods name. What the mod names stays
        // named while it or any other holds it, as the mod lets go of its own as it stops.
        GSymbolTable& Symbols;
        // The mod's hooks, removed after its Stop.
        HookGroup& Hooks;
    };

    struct ModModule
    {
        std::uint32_t Version;
        std::uint32_t Size;
        // Called once, before the title runs and after the mods it depends on have started;
        // for a mod whose manifest has "reloadable", also as the user turns it on while the
        // title runs, on the title's thread. Returns whether the mod started; one that did
        // not is not stopped.
        bool (*Start)(ModContext& context);
        // Called once the title has stopped, in the reverse of the order mods started in.
        // Its hooks are removed after it returns; its library stays loaded until the
        // process exits.
        //
        // A "reloadable" mod is also stopped as the user turns it off while the title runs,
        // on the title's thread, and its library is closed after, once no title thread runs
        // its hooks: its Stop leaves nothing that runs its code. It destroys its
        // ModSettingsPage, joins its own threads, and takes back whatever of it the runtime,
        // bRunner or another mod would call, other than its hooks, services and symbols,
        // which go by themselves. Its library may then be loaded again, its state anew.
        void (*Stop)();

        bool compatible() const noexcept
        {
            return Version == ModABIVersion && Size >= sizeof(ModModule) && Start && Stop;
        }
    };

    // What a mod does with the runtime itself.
    struct Mod
    {
        // Sets up the mod's calls into the game, through GFunction, namespace black and
        // GAllocator, and its Logger, whose lines go under the mod's ID, which each library
        // has its own of. Called first in a mod's Start.
        static void initialize(const ModContext& context)
        {
            detail::initialize(*context.Runner.Recompiler);
            detail::initializeLog(context.ID, context.Runner.Log);
        }
    };

    // BlackoutQueryMod: the mod for version, or none where it supports no such version.
    using QueryMod = const ModModule* (*)(std::uint32_t version);

    inline constexpr const char* QueryModSymbol = "BlackoutQueryMod";
}
