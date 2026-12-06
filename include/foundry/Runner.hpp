#pragma once

#include <foundry/Export.hpp>

#include <runner/Context.hpp>

namespace foundry
{
    // The runner the runtime was started with, which bRunner keeps until the process exits.
    // Valid from the runtime's start.
    FOUNDRY_API runner::Context& runner() noexcept;

    // For the runtime's start.
    FOUNDRY_API void setRunner(runner::Context& runner) noexcept;
}
