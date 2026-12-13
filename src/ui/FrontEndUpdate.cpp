#include <foundry/ui/FrontEndUpdate.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/Logger.hpp>

#include <array>
#include <utility>

namespace foundry::ui
{
    namespace
    {
        /// The front end's update, right after it has read the frame's press and before it
        /// runs the page.
        ///
        /// @note BLACK: in the front end's update (0x124330), with the front end in EBP, after
        ///     its call to 0x118B70 that reads the press: cmp dword [ebp+0x3884], 1; push ebx;
        ///     jne.
        constexpr game::CodeSite PageInput = { 0x00124374, "83 BD 84 38 00 00 01 53 0F 85" };
    }

    FrontEndUpdate::FrontEndUpdate(bjit::guest::Machine& machine) :
        hooks(machine)
    {
        constexpr std::array Sites = { PageInput };
        present = game::Present(game::CodeSearch(machine), "the front end's update", Sites);
        if (!present)
        {
            return;
        }
        hooks.HookInstruction(PageInput.Address, [this](bjit::hook::InstructionContext& context)
        {
            auto& frontEnd = *bjit::guest::ToPointer<black::FrontEnd>(context.GetRegister(bjit::guest::Register::EBP));
            for (const Handler& handler : handlers)
            {
                handler(frontEnd);
            }
        });
    }

    bool FrontEndUpdate::Add(std::string_view needs, Handler handler)
    {
        if (!present)
        {
            Logger::Warn("ui: {} disabled: front end update not hooked", needs);
            return false;
        }
        handlers.push_back(std::move(handler));
        return true;
    }
}
