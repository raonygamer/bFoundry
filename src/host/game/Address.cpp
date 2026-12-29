#include <foundry/host/game/Revision.hpp>

#include <foundry/Runner.hpp>

namespace foundry::host::game
{
    Address::operator bjit::guest::Address() const noexcept
    {
        return GetHost().Address(Value);
    }
}
