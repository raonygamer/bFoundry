#include <foundry/Runner.hpp>

namespace foundry
{
    namespace
    {
        /// The runner SetRunner keeps, or null before the runtime starts.
        runner::Context* Runner = nullptr;
    }

    runner::Context& GetRunner() noexcept
    {
        return *Runner;
    }

    void SetRunner(runner::Context& runner) noexcept
    {
        Runner = &runner;
    }
}
