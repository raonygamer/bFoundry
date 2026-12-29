#pragma once

#include <runner/tests/Suite.hpp>

#include <utility>

namespace foundry::host::tests
{
    using runner::tests::Suite;
}

namespace foundry::host::tests
{
    /// Registers a case in the host suite.
    struct TestCase : Suite
    {
        /// @param name Case description.
        /// @param body Checks to run.
        TestCase(std::string_view name, std::function<void()> body) :
            Suite("foundry-host", name, std::move(body))
        {
        }
    };
}
