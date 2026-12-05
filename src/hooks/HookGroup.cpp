#include "hooks/HookGroup.hpp"

#include <ranges>
#include <utility>

namespace blackout
{
    HookGroup::~HookGroup()
    {
        bjit::HookManager& hooks = m_Recompiler.hookManager();
        for (const bjit::HookID id : m_Hooks | std::views::reverse)
        {
            (void)hooks.unhook(id);
        }
    }

    void HookGroup::hookInstruction(bjit::Address address, bjit::InstructionHook hook)
    {
        m_Hooks.push_back(m_Recompiler.hookManager().hookInstruction(address, std::move(hook)));
    }

    void HookGroup::hookFunction(bjit::Address address, bjit::HostFunction function, bjit::CallingConvention convention, std::uint32_t argumentCount)
    {
        m_Hooks.push_back(m_Recompiler.hookManager().hookFunction(address, std::move(function), convention, argumentCount));
    }

    void HookGroup::hookReturn(bjit::Address address, bjit::HostFunction after, bjit::CallingConvention convention, std::uint32_t argumentCount)
    {
        m_Hooks.push_back(m_Recompiler.hookManager().hookReturn(address, std::move(after), convention, argumentCount));
    }
}
