#pragma once

#include <blackout/Export.hpp>

#include <blackout/HookGroup.hpp>

#include <bjit/Recompiler.hpp>

#include <mutex>
#include <vector>

namespace blackout::hooks
{
    // One owner's hooks, the runtime's or a mod's, placed through the runner's bJIT and
    // removed as it is destroyed: so that what a fix or a mod changes in the title's code
    // goes when it stops. Destroyed once the title has stopped, or before it runs.
    class BLACKOUT_API OwnedHookGroup final : public HookGroup
    {
    public:
        explicit OwnedHookGroup(bjit::Recompiler& recompiler) noexcept :
            m_Recompiler(recompiler)
        {
        }

        // Removes the group's hooks.
        ~OwnedHookGroup() override;
        OwnedHookGroup(const OwnedHookGroup&) = delete;
        OwnedHookGroup& operator=(const OwnedHookGroup&) = delete;

        using HookGroup::hookFunction;
        using HookGroup::hookInstruction;
        using HookGroup::hookReturn;

        void hookInstruction(bjit::Address address, bjit::InstructionHook hook) override;
        void hookFunction(bjit::Address address, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount) override;
        void hookReturn(bjit::Address address, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount) override;

    private:
        bjit::Recompiler& m_Recompiler;
        std::mutex m_Mutex;
        std::vector<bjit::HookID> m_Hooks;
    };
}
