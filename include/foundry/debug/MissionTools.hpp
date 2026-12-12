#pragma once

#include <foundry/Export.hpp>

#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/EnemyDirector.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/PlayerDirector.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <functional>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::debug
{
    // What the debug overlay does in a mission: the free camera, the player's and the AI's
    // commands, with their hooks, which go first as it is destroyed. Runs them at the end of
    // each frame, on the title's thread. See docs/debug-overlay.md.
    class FOUNDRY_API MissionTools
    {
    public:
        // As FreeCamera's; all outlive it.
        MissionTools(bjit::guest::Machine& recompiler, ui::FrameEnd& frameEnd, runner::Input* input, input::Controls* controls, std::function<bool()> held);
        MissionTools(const MissionTools&) = delete;
        MissionTools& operator=(const MissionTools&) = delete;

        FreeCamera& camera() noexcept
        {
            return m_Camera;
        }

        PlayerDirector& player() noexcept
        {
            return m_Player;
        }

        EnemyDirector& enemies() noexcept
        {
            return m_Enemies;
        }

    private:
        CharacterPlacement m_Placement;
        FreeCamera m_Camera;
        PlayerDirector m_Player;
        EnemyDirector m_Enemies;
        // Last, so that the hooks go before what they run.
        hooks::OwnedHookGroup m_Hooks;
    };
}
