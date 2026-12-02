#include "GuestDispatchHook.hpp"
#include "GuestCallSite.hpp"
#include "GuestCallbacks.hpp"
#include <blackout/Context.hpp>
#include <cstring>
#include <mutex>
#include <safetyhook/inline_hook.hpp>
#include <utility>
#include <windows.h>

namespace mods
{
    thread_local GuestCallSite* GuestCallSite::s_Current{};

    GuestCallSite::GuestCallSite(std::uint32_t returnAddress, Handler handler) :
        m_Previous(std::exchange(s_Current, this)),
        m_ReturnAddress(returnAddress),
        m_Handler(handler)
    {
    }

    GuestCallSite::~GuestCallSite()
    {
        s_Current = m_Previous;
    }

    bool GuestCallSite::intercept(X86Context& cpu, std::uint8_t* base, std::uint32_t target)
    {
        if (!s_Current)
            return false;
        std::uint32_t caller;
        std::memcpy(&caller, base + cpu.esp, sizeof(caller));
        for (auto* site = s_Current; site; site = site->m_Previous)
            if (caller == site->m_ReturnAddress)
                return site->m_Handler(cpu, target);
        return false;
    }

    namespace
    {
        using IndirectCall = void (*)(X86Context&, std::uint8_t*, std::uint32_t);
        safetyhook::InlineHook s_Hook;
        std::mutex s_InstallMutex;

        void indirectCall(X86Context& cpu, std::uint8_t* base, std::uint32_t address)
        {
            if (GuestCallSite::intercept(cpu, base, address))
                return;
            if (GuestCallbacks::inRange(address) && GuestCallbacks::dispatch(address, cpu, base))
                return;
            s_Hook.original<IndirectCall>()(cpu, base, address);
        }
    }

    bool GuestDispatchHook::install()
    {
        std::lock_guard lock(s_InstallMutex);
        if (s_Hook.enabled())
            return true;
        auto target = GetProcAddress(GetModuleHandleW(nullptr), "?x86_icall@@YAXAEAUX86Context@@PEAEI@Z");
        if (!target)
            return false;
        auto hook = safetyhook::InlineHook::create(target, indirectCall, safetyhook::InlineHook::StartDisabled);
        if (!hook)
            return false;
        s_Hook = std::move(*hook);
        return s_Hook.enable().has_value();
    }
}
