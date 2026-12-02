#define BLACK_MOD_HOST
#include "runtime/mods/hooks/HookRegistry.hpp"
#include <array>
#include <atomic>
#include <map>
#include <safetyhook/inline_hook.hpp>

namespace mods
{
    namespace
    {
        struct Binding
        {
            std::shared_ptr<void> Owner;
            blackout::GuestFunction Replacement;
            const std::atomic<bool>* Active;
        };

        struct Slot
        {
            safetyhook::InlineHook Hook;
            std::atomic<std::shared_ptr<Binding>> Current;
        };

        // Each bridge retains its target's trampoline. A thread already redirected into
        // the bridge can Finish even if disable has just restored the original code.
        constexpr size_t s_SlotCount = 512;
        std::array<Slot, s_SlotCount> s_Slots;
        std::map<void*, size_t> s_Assigned;

        template <size_t Index>
        void dispatch(X86Context* cpu, uint8_t* base)
        {
            auto& slot = s_Slots[Index];
            auto binding = slot.Current.load();
            if (binding && binding->Active->load())
                binding->Replacement(cpu, base);
            else
                slot.Hook.original<blackout::GuestFunction>()(cpu, base);
        }

        template <size_t... Index>
        constexpr auto bridges(std::index_sequence<Index...>)
        {
            return std::array<blackout::GuestFunction, sizeof...(Index)>{ dispatch<Index>... };
        }

        constexpr auto s_Bridges = bridges(std::make_index_sequence<s_SlotCount>{});
    }

    bool installHook(void* target, blackout::GuestFunction replacement, blackout::GuestFunction* original, const std::shared_ptr<void>& owner, const std::atomic<bool>* active)
    {
        auto found = s_Assigned.find(target);
        size_t index = found == s_Assigned.end() ? s_Assigned.size() : found->second;
        if (index == s_SlotCount)
            return false;
        auto& slot = s_Slots[index];
        if (slot.Current.load())
            return false;
        if (found == s_Assigned.end())
        {
            auto hook = safetyhook::InlineHook::create(target, reinterpret_cast<void*>(s_Bridges[index]), safetyhook::InlineHook::StartDisabled);
            if (!hook)
                return false;
            slot.Hook = std::move(*hook);
            s_Assigned.emplace(target, index);
        }
        *original = slot.Hook.original<blackout::GuestFunction>();
        slot.Current.store(std::make_shared<Binding>(Binding{ owner, replacement, active }));
        if (slot.Hook.enable())
            return true;
        slot.Current.store(nullptr);
        return false;
    }

    void removeHook(void* target)
    {
        auto& slot = s_Slots.at(s_Assigned.at(target));
        slot.Current.store(nullptr);
        (void)slot.Hook.disable();
    }
}
