#include <blackout/fixes/FilmUpdate.hpp>

#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/Logger.hpp>

#include <array>
#include <utility>

namespace blackout::fixes
{
    namespace
    {
        // The front end's update of its film player, with the front end in EBP: lea eax,
        // [ebp+0x4C]; call 0x209DC0; cmp dword [ebp+0x1F4], 0x37.
        constexpr game::CodeSite Update = { 0x0020F0DE, "8D 45 4C E8 ? ? ? ? 83 BD F4 01 00 00 37" };
    }

    FilmUpdate::FilmUpdate(bjit::Recompiler& recompiler) :
        m_Hooks(recompiler)
    {
        constexpr std::array sites = { Update };
        m_Present = game::present(game::CodeSearch(recompiler), "the front end's film update", sites);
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
            m_Hooks.hookInstruction(Update.Address, [this](bjit::InstructionContext& context)
            {
                auto& frontEnd = *bjit::toPointer<layout::FrontEnd>(context.registerValue(bjit::Register::EBP));
                for (const Handler& handler : m_Handlers)
                {
                    handler(frontEnd);
                }
            });
        }
        m_Handlers.push_back(std::move(handler));
        return true;
    }
}
