#pragma once

#include <foundry/Export.hpp>

#include <foundry/HookGroup.hpp>

#include <bjit/guest/Machine.hpp>

#include <mutex>
#include <vector>

namespace foundry::hooks
{
    // One owner's hooks, the runtime's or a mod's, placed through the runner's bJIT and
    // removed as it is destroyed: so that what a fix or a mod changes in the title's code
    // goes when it stops. Destroyed once the title has stopped, or before it runs.
    class FOUNDRY_API OwnedHookGroup final : public HookGroup
    {
    public:
        explicit OwnedHookGroup(bjit::guest::Machine& recompiler) noexcept :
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

        void hookInstruction(bjit::guest::Address address, bjit::hook::InstructionHook hook) override;
        void hookFunction(bjit::guest::Address address, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits) override;
        void hookReturn(bjit::guest::Address address, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount) override;

    private:
        bjit::guest::Machine& m_Recompiler;
        std::mutex m_Mutex;
        std::vector<bjit::hook::ID> m_Hooks;
    };
}
