#pragma once

#include <blackout/Export.hpp>

#include <brunner/RunnerContext.hpp>

namespace blackout
{
    // The runner the runtime was started with, which bRunner keeps until the process exits.
    // Valid from the runtime's start.
    BLACKOUT_API brunner::RunnerContext& runner() noexcept;

    // For the runtime's start.
    BLACKOUT_API void setRunner(brunner::RunnerContext& runner) noexcept;
}
