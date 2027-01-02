#pragma once

#include <foundry/Export.hpp>

#include <foundry/HookGroup.hpp>

#include <bjit/guest/Machine.hpp>

#include <cstddef>
#include <mutex>
#include <vector>

/// Registration and teardown of title hooks owned by individual modules.
namespace foundry::hooks
{
    /// Keeps the runtime's or one mod's hooks together so they leave the title when their owner stops.
    ///
    /// @note The machine must outlive this group. After removal, wait for active hooks before unloading their code.
    class FOUNDRY_API OwnedHookGroup final : public HookGroup
    {
    public:
        /// Starts a group without installing any hooks.
        ///
        /// @param guestMachine Machine whose hook manager owns the registrations.
        explicit OwnedHookGroup(bjit::guest::Machine& guestMachine) noexcept :
            machine(guestMachine)
        {
        }

        /// Removes hooks in reverse order of registration.
        ~OwnedHookGroup() override;
        /// Prevent new registrations and withdraw hooks while the group is still alive.
        /// @return Whether callbacks need to drain before destroying their owner.
        bool Close();
        /// Keeps responsibility for removal with a single group.
        OwnedHookGroup(const OwnedHookGroup&) = delete;
        /// Keeps responsibility for removal with a single group.
        OwnedHookGroup& operator=(const OwnedHookGroup&) = delete;

        /// @param id Registration returned by the machine's hook manager.
        /// @return Whether this group installed it.
        bool Owns(bjit::hook::ID id) const;

        /// @return Hooks this group has installed.
        std::size_t GetCount() const
        {
            std::scoped_lock lock(mutex);
            return hooks.size();
        }

        using HookGroup::HookFunction;
        using HookGroup::HookInstruction;
        using HookGroup::HookReturn;

        /// Intercepts execution at an instruction until the owner stops.
        ///
        /// @param address Guest instruction or function entry in the running release.
        /// @param hook Callback invoked with the live instruction context.
        void HookInstruction(bjit::guest::Address address, bjit::hook::InstructionHook hook) override;
        /// Replaces a title function and retains the registration for teardown.
        ///
        /// @param address Guest instruction or function entry in the running release.
        /// @param function Replacement that reads arguments and sets the title's result.
        /// @param convention Title calling convention used to build the call frame.
        /// @param argumentCount Number of argument words in the binding.
        /// @param traits Machine state and title memory access required by the replacement.
        void HookFunction(bjit::guest::Address address, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits) override;
        /// Observes a title function's return until the owner stops.
        ///
        /// @param address Guest instruction or function entry in the running release.
        /// @param after Callback observing the call frame after the original function returns.
        /// @param convention Title calling convention used to build the call frame.
        /// @param argumentCount Number of argument words in the binding.
        void HookReturn(bjit::guest::Address address, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount) override;

    private:
        bjit::guest::Machine& machine;     ///< Supplies the hook manager through the group's destruction.
        mutable std::mutex mutex;          ///< Serializes recording registrations made by different threads.
        bool closed = false;               ///< Reject registrations during teardown.
        std::vector<bjit::hook::ID> hooks; ///< Registration IDs in installation order.
    };
}
