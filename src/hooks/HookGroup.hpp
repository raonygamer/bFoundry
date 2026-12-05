#pragma once

#include <bjit/HookManager.hpp>
#include <bjit/Recompiler.hpp>

#include <cstdint>
#include <vector>

namespace blackout
{
    // Hooks placed through the runner's bJIT for one owner, and removed with it: so that
    // what a fix or a mod changes in the title's code goes when it stops. Hooks are placed
    // before the title runs, or from the title's threads; the group is destroyed once the
    // title has stopped.
    class HookGroup
    {
    public:
        explicit HookGroup(bjit::Recompiler& recompiler) noexcept :
            m_Recompiler(recompiler)
        {
        }

        // Removes the group's hooks.
        ~HookGroup();
        HookGroup(const HookGroup&) = delete;
        HookGroup& operator=(const HookGroup&) = delete;

        bjit::Recompiler& recompiler() const noexcept
        {
            return m_Recompiler;
        }

        // As bJIT's HookManager's.
        void hookInstruction(bjit::Address address, bjit::InstructionHook hook);
        void hookFunction(bjit::Address address, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount);
        void hookReturn(bjit::Address address, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount);

    private:
        bjit::Recompiler& m_Recompiler;
        std::vector<bjit::HookID> m_Hooks;
    };
}
