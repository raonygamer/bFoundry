#include "Core.hpp"
#include "memory/GuestMemory.hpp"

bool core::Core::start(const blackout::ModAPI& api)
{
    return core::GuestMemory::publish(api);
}
