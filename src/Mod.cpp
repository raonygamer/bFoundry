#include <blackout/Core.hpp>
#include <limits>

namespace {
const blackout::ModAPI* s_API;

bool Read(std::uint32_t address, void* output, std::size_t size) {
    return s_API->ReadGuest(address, output, size) != 0;
}

bool ReadSymbol(const char* name, std::uint32_t offset, void* output, std::size_t size) {
    auto symbol = s_API->FindSymbol(name);
    if (!symbol || offset > std::numeric_limits<std::uint32_t>::max() - symbol->GuestAddress) return false;
    return Read(symbol->GuestAddress + offset, output, size);
}
constexpr blackout::Core s_Core{Read, ReadSymbol};
}

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    s_API = api;
    return api->PublishService(api->Owner, blackout::CoreService, &s_Core);
}
