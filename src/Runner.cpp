#include <foundry/Runner.hpp>

#include <foundry/host/Run.hpp>

namespace foundry
{
    namespace
    {
        host::Context* Current = nullptr; ///< Published before any title thread starts, cleared after they stop.
    }

    host::Scope::Scope(host::Context& session) noexcept
    {
        Current = &session;
    }

    host::Scope::~Scope()
    {
        Current = nullptr;
    }

    runner::Context& GetRunner() noexcept
    {
        return GetHost().Runner;
    }

    host::Context& GetHost() noexcept
    {
        return *Current;
    }
}
