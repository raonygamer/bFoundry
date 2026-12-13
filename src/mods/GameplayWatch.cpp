#include <foundry/mods/GameplayWatch.hpp>

#include <foundry/black/Game.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/mods/ModManager.hpp>

#include <foundry/Logger.hpp>

#include <array>

namespace foundry::mods
{
    namespace
    {
        /// The front end's update, which the game's loop runs each frame.
        ///
        /// @note Checked by its first instructions: sub esp, 0x148; push ebp;
        ///       mov ebp, [esp+0x150]; fld dword [ebp+0x377C].
        constexpr game::CodeSite FrontEndUpdate = { 0x00124330, "81 EC 48 01 00 00 55 8B AC 24 50 01 00 00 D9 85 7C 37 00 00" };
    }

    GameplayWatch::GameplayWatch(bjit::guest::Machine& machine, ModManager& modManager) :
        manager(modManager),
        hooks(machine)
    {
        constexpr std::array Sites = { FrontEndUpdate };
        if (!game::Present(game::CodeSearch(machine), "the mods' activation", Sites))
        {
            Logger::Warn("mods: activation disabled: gameplay not detected");
            return;
        }
        hooks.HookInstruction(FrontEndUpdate.Address, [this](bjit::hook::InstructionContext&)
        {
            manager.Update(IsGameplay());
        });
    }

    bool GameplayWatch::IsGameplay() noexcept
    {
        const black::Game* const game = black::Game::Get();
        return game && black::World::Get() && !game->IsInFrontEnd();
    }
}
