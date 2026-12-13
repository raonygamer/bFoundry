#include <foundry/fixes/FilmUpdate.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/Logger.hpp>

#include <array>
#include <utility>

namespace foundry::fixes
{
    /// Instruction identifying the shared film update.
    namespace
    {
        /// Point before the front end steps its embedded film player.
        ///
        /// @note The front end state's update of its film player, with the state in EBP: lea eax, [ebp+0x4C];
        ///       call 0x209DC0; cmp dword [ebp+0x1F4], 0x37.
        constexpr game::CodeSite Update = { 0x0020F0DE, "8D 45 4C E8 ? ? ? ? 83 BD F4 01 00 00 37" };
    }

    FilmUpdate::FilmUpdate(bjit::guest::Machine& machine) :
        hooks(machine)
    {
        constexpr std::array Sites = { Update };
        present = game::Present(game::CodeSearch(machine), "the front end's film update", Sites);
    }

    bool FilmUpdate::Add(std::string_view needs, Handler handler)
    {
        if (!present)
        {
            Logger::Warn("fixes: {} disabled: film update not hooked", needs);
            return false;
        }
        if (handlers.empty())
        {
            hooks.HookInstruction(Update.Address, [this](bjit::hook::InstructionContext& context)
            {
                auto& state = *bjit::guest::ToPointer<black::FrontEndState>(context.GetRegister(bjit::guest::Register::EBP));
                for (const Handler& registered : handlers)
                {
                    registered(state);
                }
            });
        }
        handlers.push_back(std::move(handler));
        return true;
    }
}
