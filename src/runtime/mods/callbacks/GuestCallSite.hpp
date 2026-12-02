#pragma once
#include <blackout/ModAPI.hpp>

namespace mods
{
    // Intercept an indirect call from a single retail instruction during a synchronous guest draw.
    // Returning true consumes the call. The handler performs the calling convention's return.
    class GuestCallSite
    {
    public:
        using Handler = bool (*)(X86Context&, std::uint32_t);
        GuestCallSite(std::uint32_t returnAddress, Handler handler);
        ~GuestCallSite();
        GuestCallSite(const GuestCallSite&) = delete;
        GuestCallSite& operator=(const GuestCallSite&) = delete;
        static bool intercept(X86Context& cpu, std::uint8_t* base, std::uint32_t target);

    private:
        static thread_local GuestCallSite* s_Current;
        GuestCallSite* m_Previous;
        std::uint32_t m_ReturnAddress;
        Handler m_Handler;
    };
}
