#pragma once

#include <runner/package/Path.hpp>

#include <foundry/GSymbolTable.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Identifier.hpp>
#include <foundry/Logger.hpp>
#include <foundry/ModIdentity.hpp>
#include <foundry/Title.hpp>
#include <foundry/host/Context.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>

namespace foundry::graphics
{
    class Producer;
    class FilterProvider;
}

/// Exports the module query function with C linkage for the platform loader.
#if defined(_WIN32)
#define FOUNDRY_EXPORT extern "C" __declspec(dllexport)
#else
#define FOUNDRY_EXPORT extern "C" __attribute__((visibility("default")))
#endif

/// Runtime services shared with mods loaded from bRunner's mods folder.
///
/// Each package supplies a mod.json naming its lowercase `id`, snake_case `namespace`, `uuid`, `version`, per-system `executables` for
/// `linux` or `windows`, `api_version` and `dependencies`. The foundry_add_mod function in cmake/FoundryMod.cmake
/// generates the manifest from mod.json.in and exposes the metadata as `FOUNDRY_MOD_` definitions.
///
/// The library name uses the ID in PascalCase. For `my-mod` the names are `libMyMod.so` and `MyMod.dll`. Export
/// FoundryQueryMod so the runtime can request the interface for ModABIVersion.
///
/// The bFoundry::SDK target supplies headers and libraries from the runtime, bRunner and bJIT. Mods may also link
/// the libraries of their dependencies. The runtime loads dependencies first so the platform loader can find them
/// by name.
///
/// Start calls Mod::Initialize before using Logger or calling the game through GFunction, GPointer and
/// GAllocator. Use the context for bRunner, symbol lookup and the mod's HookGroup, and GetRuntime for the runtime
/// services.
namespace foundry
{
    /// Mod ABI revision declared as `api_version` in the manifest.
    inline constexpr std::uint32_t ModABIVersion = 89;

    /// Runtime services and package paths available to the mod until it stops.
    struct ModContext
    {
        runner::Context& Runner; ///< Core, kernel and translator shared with the runtime.
        host::Context& Host;     ///< Title revision and bFoundry's platform services.
        /// Mod ID from the manifest, backed by the loaded package.
        std::string_view ID;
        /// Root directory of the installed package.
        runner::package::Path Directory;
        /// Writable directory for data kept between runs, created if missing.
        std::filesystem::path DataDirectory;
        /// Shared title registry. Release the mod's symbol references at shutdown. Other holders keep their names
        /// registered.
        GSymbolTable& Symbols;
        /// Registrations owned by this mod and removed after Stop returns.
        HookGroup& Hooks;
        const ModIdentity Self; ///< Identity supplied by the loader, borrowed for registrations until Stop.
        /// Optional rendering callbacks assigned by the mod during Start. Borrowed until Stop begins.
        graphics::Producer* Graphics = nullptr;
        std::span<const Identifier> DrawViews;       ///< Stable view IDs supplied at startup. Empty selects the viewmodel.
        graphics::FilterProvider* Filters = nullptr; ///< Optional colour graph declarations borrowed until Stop begins.
        std::int32_t DrawOrder = 0;                  ///< Order relative to the title, which uses zero. Equal values use startup order.
    };

    /// Lifecycle callbacks returned by a mod's FoundryQueryMod entry point.
    struct ModModule
    {
        std::uint32_t Version; ///< ABI version supported by this callback table.
        std::uint32_t Size;    ///< Size in bytes of the table provided by the mod.
        /// Starts the mod once its dependencies are running, before title execution or on the title thread when a
        /// reloadable mod is activated.
        ///
        /// Receives the mod context and returns true on success. The runtime does not call Stop for a failed
        /// start.
        bool (*Start)(ModContext& context);
        /// Stops the mod after title execution in reverse startup order. The runtime removes its hooks afterwards
        /// and keeps the library loaded until process exit.
        ///
        /// For a reloadable mod the title thread also calls Stop when disabling the mod during play. Destroy its
        /// ModSettingsPage, join worker threads and withdraw callbacks from bRunner, the runtime and other mods.
        /// Release symbol handles. The runtime removes hooks and waits for title threads to leave them before
        /// closing the library. A subsequent load starts with fresh state.
        void (*Stop)();
        std::string_view Namespace; ///< FOUNDRY_MOD_NAMESPACE, checked against the installed manifest.

        /// Checks whether the runtime can use this callback table.
        ///
        /// @return True for the current ABI, a sufficiently large table and both callbacks.
        bool IsCompatible() const noexcept
        {
            return Version == ModABIVersion && Size >= sizeof(ModModule) && Start && Stop;
        }
    };

    /// Initializes the calling mod's library-local services.
    struct Mod
    {
        /// Binds GFunction, namespace black and GAllocator to the title machine and labels Logger lines with the
        /// mod ID.
        ///
        /// Call first in the mod's Start callback.
        ///
        /// @param context Services supplied to this mod by the runtime.
        static void Initialize(const ModContext& context)
        {
            detail::Initialize(*context.Runner.Machine);
            detail::InitializeLog(context.ID, context.Runner.Log);
        }
    };

    /// Signature of FoundryQueryMod, which accepts the requested ABI version and returns a borrowed callback
    /// table or null for an unsupported version.
    using QueryMod = const ModModule* (*)(std::uint32_t version);

    inline constexpr const char* QueryModSymbol = "FoundryQueryMod"; ///< Export name used to query a mod library.
}
