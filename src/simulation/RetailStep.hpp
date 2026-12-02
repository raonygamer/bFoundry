#pragma once
#include <blackout/ModAPI.hpp>

namespace simulation
{
    // Each translated entry needs its own trampoline, even where two entries
    // apply the same correction to a register.
    template <std::uint32_t Address>
    class RetailStep
    {
    public:
        template <void (*Adjust)(X86Context&)>
        static bool install(const blackout::ModAPI& api)
        {
            return api.registerHook(Address, [](X86Context* cpu, std::uint8_t* base)
            {
                Adjust(*cpu);
                s_Original(cpu, base);
            }, &s_Original) != 0;
        }

    private:
        static inline blackout::GuestFunction s_Original{};
    };
}
