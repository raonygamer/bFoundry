#include <blackout/hooks/OwnedHookGroup.hpp>

#include <blackout/Title.hpp>

#include <ranges>
#include <utility>

namespace blackout::hooks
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
        bjit::HookManager& manager = m_Recompiler.hookManager();
        for (const bjit::HookID id : m_Hooks | std::views::reverse)
        {
            (void)manager.unhook(id);
        }
    }

    void OwnedHookGroup::hookInstruction(bjit::Address address, bjit::InstructionHook hook)
    {
        const bjit::HookID id = m_Recompiler.hookManager().hookInstruction(address, [hook = std::move(hook)](bjit::InstructionContext& context)
        {
            runHook(context, hook);
        });
        std::scoped_lock lock(m_Mutex);
        m_Hooks.push_back(id);
    }

    void OwnedHookGroup::hookFunction(bjit::Address address, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount)
    {
        const bjit::HookID id = m_Recompiler.hookManager().hookFunction(address, [function = std::move(function)](bjit::CallFrame& frame)
        {
            runHook(frame, function);
        }, convention, argumentCount);
        std::scoped_lock lock(m_Mutex);
        m_Hooks.push_back(id);
    }

    void OwnedHookGroup::hookReturn(bjit::Address address, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount)
    {
        const bjit::HookID id = m_Recompiler.hookManager().hookReturn(address, [after = std::move(after)](bjit::CallFrame& frame)
        {
            runHook(frame, after);
        }, convention, argumentCount);
        std::scoped_lock lock(m_Mutex);
        m_Hooks.push_back(id);
    }
}
