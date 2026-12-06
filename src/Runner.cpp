#include <foundry/Runner.hpp>

namespace foundry
{
    namespace
    {
        runner::Context* s_Runner = nullptr;
    }

    runner::Context& runner() noexcept
    {
        return *s_Runner;
    }

    void setRunner(runner::Context& runner) noexcept
    {
        s_Runner = &runner;
    }
}
