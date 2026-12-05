#pragma once

#include <brunner/RunnerContext.hpp>

namespace blackout
{
    // The runner the runtime was started with, which bRunner keeps until the process exits.
    // Valid from the runtime's start.
    brunner::RunnerContext& runner() noexcept;

    // For the runtime's start.
    void setRunner(brunner::RunnerContext& runner) noexcept;
}
