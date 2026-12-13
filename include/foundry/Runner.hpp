#pragma once

#include <foundry/Export.hpp>

#include <runner/Context.hpp>

namespace foundry
{
    /// The runner the runtime was started with, which bRunner keeps until the process exits.
    ///
    /// @return The runner's context.
    /// @note Valid from the runtime's start, once SetRunner has been called; calling it before
    ///       dereferences null.
    FOUNDRY_API runner::Context& GetRunner() noexcept;

    /// Keeps the runner the runtime was started with, for GetRunner. Called once, as the
    /// runtime starts.
    ///
    /// @param runner The runner's context, which bRunner keeps until the process exits.
    FOUNDRY_API void SetRunner(runner::Context& runner) noexcept;
}
