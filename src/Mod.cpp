#include "runtime/mods/lifecycle/ModManager.hpp"

BLACKOUT_EXPORT const blackout::Runtime* BlackoutQueryRuntime(std::uint32_t version)
{
    static constexpr blackout::Runtime s_Providers[]{
        { 2, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 3, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { 4, sizeof(blackout::Runtime), mods::start, mods::shutdown },
        { blackout::RuntimeABIVersion, sizeof(blackout::Runtime), mods::start, mods::shutdown }
    };
    for (const auto& provider : s_Providers)
        if (provider.Version == version)
            return &provider;
    return nullptr;
}
