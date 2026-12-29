#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/Context.hpp>

namespace foundry
{
    /// @return The bootstrap services borrowed for the current title session.
    /// @pre The runtime is running or stopping its mods.
    FOUNDRY_API runner::Context& GetRunner() noexcept;

    /// @return The current BLACK revision, platform services and title bindings.
    /// @pre The runtime is running or stopping its mods.
    FOUNDRY_API host::Context& GetHost() noexcept;
}
