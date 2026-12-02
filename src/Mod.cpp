#include "runtime/mods/lifecycle/ModManager.hpp"

BLACKOUT_EXPORT const blackout::Runtime* BlackoutQueryRuntime(std::uint32_t version)
{
    static constexpr blackout::Runtime s_Runtime{ blackout::RuntimeABIVersion, sizeof(blackout::Runtime), mods::start, mods::tick, mods::shutdown };
    return version == s_Runtime.Version ? &s_Runtime : nullptr;
}
