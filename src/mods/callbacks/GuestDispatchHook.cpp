#include "GuestDispatchHook.hpp"
#include "GuestCallbacks.hpp"
#include <mutex>
#include <safetyhook/inline_hook.hpp>
#include <windows.h>

namespace mods
{
    namespace
    {
        using IndirectCall = void (*)(X86Context&, std::uint8_t*, std::uint32_t);
        safetyhook::InlineHook s_Hook;
        std::mutex s_InstallMutex;

        void indirectCall(X86Context& cpu, std::uint8_t* base, std::uint32_t address)
        {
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
