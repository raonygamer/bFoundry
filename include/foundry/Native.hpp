#pragma once

#include <runner/package/Path.hpp>

#include <foundry/GSymbolTable.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Identifier.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Mod.hpp>
#include <foundry/ModIdentity.hpp>
#include <foundry/Title.hpp>
#include <foundry/host/Context.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>

namespace foundry
{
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
        /// Registrations withdrawn before OnUnload.
        HookGroup& Hooks;
        const ModIdentity Self; ///< Identity supplied by the loader, borrowed for registrations until Stop.
    };

    /// Opt-in access to the existing C++ SDK. Requires a matching native SDK and toolchain.
    /// Changes to native layouts require a new revision here, independent of the loader.
    struct Native
    {
        static constexpr const char* Name = "foundry:native";    ///< Native title and runtime access.
        static constexpr foundry::Version Version = { 1, 0, 0 }; ///< Revision of the linked C++ contract.
        void* Handle;                                            ///< Borrowed native context.

        /// Bind this library's title functions and logger once during OnLoad.
        /// @return Native services valid until the module stops.
        ModContext& Open() const
        {
            auto& context = *static_cast<ModContext*>(Handle);
            if (context.Runner.Version != runner::Context::CurrentVersion || !context.Runner.Machine)
                throw std::runtime_error("incompatible runner context");
            detail::Initialize(*context.Runner.Machine);
            detail::InitializeLog(context.ID, context.Runner.Log);
            return context;
        }
    };
}
