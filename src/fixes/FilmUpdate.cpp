#include <foundry/fixes/FilmUpdate.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/Logger.hpp>

#include <array>
#include <utility>

namespace foundry::fixes
{
    namespace
    {
        // The front end state's update of its film player, with the state in EBP: lea eax,
        // [ebp+0x4C]; call 0x209DC0; cmp dword [ebp+0x1F4], 0x37.
        constexpr game::CodeSite Update = { 0x0020F0DE, "8D 45 4C E8 ? ? ? ? 83 BD F4 01 00 00 37" };
    }

    FilmUpdate::FilmUpdate(bjit::guest::Machine& recompiler) :
        m_Hooks(recompiler)
    {
        constexpr std::array Sites = { Update };
        m_Present = game::present(game::CodeSearch(recompiler), "the front end's film update", Sites);
    }

    bool FilmUpdate::add(std::string_view needs, Handler handler)
    {
        if (!m_Present)
        {
            Logger::warn("fixes: {} disabled: film update not hooked", needs);
            return false;
        }
        if (m_Handlers.empty())
        {
            m_Hooks.hookInstruction(Update.Address, [this](bjit::hook::InstructionContext& context)
            {
                auto& state = *bjit::guest::ToPointer<black::FrontEndState>(context.GetRegister(bjit::guest::Register::EBP));
                for (const Handler& handler : m_Handlers)
                {
                    handler(state);
                }
            });
        }
        m_Handlers.push_back(std::move(handler));
        return true;
    }
}
