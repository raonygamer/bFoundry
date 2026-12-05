#include <blackout/Runner.hpp>

namespace blackout
{
    namespace
    {
        brunner::RunnerContext* s_Runner = nullptr;
    }

    brunner::RunnerContext& runner() noexcept
    {
        return *s_Runner;
    }

    void setRunner(brunner::RunnerContext& runner) noexcept
    {
        s_Runner = &runner;
    }
}
