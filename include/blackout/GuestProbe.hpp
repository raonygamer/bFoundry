#pragma once
#include <blackout/ServiceRef.hpp>

namespace blackout
{
    using GuestCondition = bool (*)(X86Context&);

    struct GuestProbes
    {
        Handle (*Install)(void* owner, std::uint32_t entry, GuestCondition condition, std::uint32_t alternate);

        Handle install(const ModAPI& owner, std::uint32_t entry, GuestCondition condition, std::uint32_t alternate = 0) const
        {
            return Install(owner.Owner, entry, condition, alternate);
        }
    };

    inline constexpr char GuestProbesService[] = "guest.probes.1";

    struct GuestProbe
    {
        GuestCondition Invoke;

        Handle install(const ModAPI& api, std::uint32_t entry, std::uint32_t alternate = 0) const
        {
            ServiceRef<GuestProbes> probes(api, GuestProbesService);
            return probes ? probes->install(api, entry, Invoke, alternate) : 0;
        }
    };
}
