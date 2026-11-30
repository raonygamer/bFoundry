#include "memory/GuestMemory.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*) {
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) &&
           core::GuestMemory::publish(*api);
}
