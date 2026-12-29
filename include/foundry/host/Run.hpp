#pragma once

#include <foundry/Export.hpp>

#include <foundry/host/Context.hpp>
#include <foundry/mods/Manifest.hpp>

namespace foundry::host
{
    /// Makes the active session visible to game callbacks and withdraws it on teardown.
    class FOUNDRY_API Scope
    {
    public:
        /// @param session Services owned by the calling thread for this launch.
        explicit Scope(Context& session) noexcept;
        /// Withdraws this session after the last service has stopped.
        ~Scope();

        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };

    /// Validates BLACK, starts the selected host services and serves the window until the title stops.
    ///
    /// @param core Loaded executable with its attached Xbox kernel.
    /// @param options Validated runtime options.
    /// @param manifest Runtime package metadata.
    /// @return Process exit code.
    FOUNDRY_API int Run(runner::Context& core, Options options, mods::Manifest manifest);

    /// Starts a session with the requested local tools.
    ///
    /// @param core Loaded title and kernel.
    /// @param options Validated flags including local tool access.
    /// @param manifest Runtime package metadata.
    /// @return Process exit code.
    FOUNDRY_API int Run(runner::Context& core, LaunchOptions options, mods::Manifest manifest);
}
