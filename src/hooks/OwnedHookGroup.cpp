#include <foundry/hooks/OwnedHookGroup.hpp>

#include <foundry/Title.hpp>

#include <algorithm>
#include <ranges>
#include <utility>

namespace foundry::hooks
{
    namespace
    {
        /// Invokes a hook, leaving execution where the title resumed if a nested title call never returned.
        ///
        /// @tparam Context Instruction context or title call frame.
        /// @tparam Hook Callback accepting a reference to the context.
        /// @param context Live state for this invocation.
        /// @param hook Installed handler, whose TitleCallEnded is consumed here.
        template <typename Context, typename Hook>
        void RunHook(Context& context, const Hook& hook)
        {
            try
            {
                hook(context);
            }
            catch (const TitleCallEnded&)
            {
            }
        }
    }

    OwnedHookGroup::~OwnedHookGroup()
    {
        bjit::hook::Manager& manager = machine.GetHookManager();
        for (const bjit::hook::ID id : hooks | std::views::reverse)
        {
            (void)manager.Unhook(id);
        }
    }

    bool OwnedHookGroup::Owns(bjit::hook::ID id) const
    {
        std::scoped_lock lock(mutex);
        return std::ranges::contains(hooks, id);
    }

    void OwnedHookGroup::HookInstruction(bjit::guest::Address address, bjit::hook::InstructionHook hook)
    {
        const bjit::hook::ID id = machine.GetHookManager().HookInstruction(address, [hook = std::move(hook)](bjit::hook::InstructionContext& context)
        {
            RunHook(context, hook);
        });
        std::scoped_lock lock(mutex);
        hooks.push_back(id);
    }

    void OwnedHookGroup::HookFunction(bjit::guest::Address address, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits)
    {
        const bjit::hook::ID id = machine.GetHookManager().HookFunction(address, [function = std::move(function)](bjit::guest::CallFrame& frame)
        {
            RunHook(frame, function);
        }, convention, argumentCount, traits);
        std::scoped_lock lock(mutex);
        hooks.push_back(id);
    }

    void OwnedHookGroup::HookReturn(bjit::guest::Address address, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount)
    {
        const bjit::hook::ID id = machine.GetHookManager().HookReturn(address, [after = std::move(after)](bjit::guest::CallFrame& frame)
        {
            RunHook(frame, after);
        }, convention, argumentCount);
        std::scoped_lock lock(mutex);
        hooks.push_back(id);
    }
}
