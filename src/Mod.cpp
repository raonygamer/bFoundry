#include "runtime/mods/lifecycle/ModManager.hpp"

BLACKOUT_EXPORT const blackout::Runtime* BlackoutQueryRuntime(std::uint32_t version)
{
    static constexpr blackout::Runtime s_Runtime{ blackout::RuntimeABIVersion, sizeof(blackout::Runtime), mods::start, mods::shutdown };
    // ABI 2 hosts perform port composition themselves and consume the original input services.
    static constexpr blackout::Runtime s_Legacy{ 2, sizeof(blackout::Runtime), mods::start, mods::shutdown };
    static constexpr blackout::Runtime s_PortMapping{ 3, sizeof(blackout::Runtime), mods::start, mods::shutdown };
    if (version == s_PortMapping.Version)
        return &s_PortMapping;
    if (version == s_Legacy.Version)
        return &s_Legacy;
    return version == s_Runtime.Version ? &s_Runtime : nullptr;
}
