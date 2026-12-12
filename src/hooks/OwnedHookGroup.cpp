#include <foundry/hooks/OwnedHookGroup.hpp>

#include <foundry/Title.hpp>

#include <ranges>
#include <utility>

namespace foundry::hooks
{
    namespace
    {
        // Runs a hook, which returns at once where a call it makes into the title does not
        // return: the thread goes on where the title went.
        template <typename Context, typename Hook>
        void runHook(Context& context, const Hook& hook)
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
        bjit::hook::Manager& manager = m_Recompiler.GetHookManager();
        for (const bjit::hook::ID id : m_Hooks | std::views::reverse)
        {
            (void)manager.Unhook(id);
        }
    }

    void OwnedHookGroup::hookInstruction(bjit::guest::Address address, bjit::hook::InstructionHook hook)
    {
        const bjit::hook::ID id = m_Recompiler.GetHookManager().HookInstruction(address, [hook = std::move(hook)](bjit::hook::InstructionContext& context)
        {
            runHook(context, hook);
        });
        std::scoped_lock lock(m_Mutex);
        m_Hooks.push_back(id);
    }

    void OwnedHookGroup::hookFunction(bjit::guest::Address address, bjit::guest::HostFunction function, bjit::guest::CallingConvention convention, std::uint32_t argumentCount, bjit::guest::BindingTraits traits)
    {
        const bjit::hook::ID id = m_Recompiler.GetHookManager().HookFunction(address, [function = std::move(function)](bjit::guest::CallFrame& frame)
        {
            runHook(frame, function);
        }, convention, argumentCount, traits);
        std::scoped_lock lock(m_Mutex);
        m_Hooks.push_back(id);
    }

    void OwnedHookGroup::hookReturn(bjit::guest::Address address, bjit::guest::HostFunction after, bjit::guest::CallingConvention convention, std::uint32_t argumentCount)
    {
        const bjit::hook::ID id = m_Recompiler.GetHookManager().HookReturn(address, [after = std::move(after)](bjit::guest::CallFrame& frame)
        {
            runHook(frame, after);
        }, convention, argumentCount);
        std::scoped_lock lock(m_Mutex);
        m_Hooks.push_back(id);
    }
}
