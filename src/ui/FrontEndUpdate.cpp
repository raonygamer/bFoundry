#include <blackout/ui/FrontEndUpdate.hpp>

#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/Logger.hpp>

#include <array>
#include <utility>

namespace blackout::ui
{
    namespace
    {
        // The front end's update (0x124330), with the front end in EBP, right after it has
        // read the frame's press (call 0x118B70) and before it runs the page: cmp dword
        // [ebp+0x3884], 1; push ebx; jne.
        constexpr game::CodeSite PageInput = { 0x00124374, "83 BD 84 38 00 00 01 53 0F 85" };
    }

    FrontEndUpdate::FrontEndUpdate(bjit::Recompiler& recompiler) :
        m_Hooks(recompiler)
    {
        constexpr std::array sites = { PageInput };
        m_Present = game::present(game::CodeSearch(recompiler), "the front end's update", sites);
        if (!m_Present)
        {
            return;
        }
        m_Hooks.hookInstruction(PageInput.Address, [this](bjit::InstructionContext& context)
        {
            auto& frontEnd = *bjit::toPointer<fixes::layout::FrontEnd>(context.registerValue(bjit::Register::EBP));
            for (const Handler& handler : m_Handlers)
            {
                handler(frontEnd);
            }
        });
    }

    bool FrontEndUpdate::add(std::string_view needs, Handler handler)
    {
        if (!m_Present)
        {
            Logger::warn("{} left out: the front end's update is not hooked", needs);
            return false;
        }
        m_Handlers.push_back(std::move(handler));
        return true;
    }
}
