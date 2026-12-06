#include <blackout/mods/GameplayWatch.hpp>

#include <blackout/fixes/WorldLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/mods/ModManager.hpp>

#include <blackout/Logger.hpp>

#include <array>

namespace blackout::mods
{
    namespace
    {
        // The front end's update, as it starts: sub esp, 0x148; push ebp; mov ebp, [esp+0x150];
        // fld dword [ebp+0x377C].
        constexpr game::CodeSite FrontEndUpdate = { 0x00124330, "81 EC 48 01 00 00 55 8B AC 24 50 01 00 00 D9 85 7C 37 00 00" };
    }

    GameplayWatch::GameplayWatch(bjit::Recompiler& recompiler, ModManager& manager) :
        m_Manager(manager),
        m_Hooks(recompiler)
    {
        constexpr std::array sites = { FrontEndUpdate };
        if (!game::present(game::CodeSearch(recompiler), "the mods' activation", sites))
        {
            Logger::warn("mods: activation disabled: gameplay not detected");
            return;
        }
        m_Hooks.hookInstruction(FrontEndUpdate.Address, [this](bjit::InstructionContext&)
        {
            m_Manager.update(gameplay());
        });
    }

    bool GameplayWatch::gameplay() noexcept
    {
        const fixes::layout::Game* const game = fixes::layout::Game::get();
        return game && fixes::layout::World::get() && !game->inFrontEnd();
    }
}
