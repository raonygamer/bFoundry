#pragma once

#include <foundry/Export.hpp>

#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/EnemyDirector.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/PlayerDirector.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <functional>

/// Translation and execution services supplied by the host machine.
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
    /// Owns the debug overlay's camera and mission commands, described in docs/debug-overlay.md.
    ///
    /// @note Updates run at frame end on the title thread. Stop dispatch before destroying the tools.
    class FOUNDRY_API MissionTools
    {
    public:
        /// Installs camera and AI hooks and schedules all frame updates.
        ///
        /// @note The machine, dispatcher and any input services must outlive the tools.
        /// @param machine Guest machine receiving the hooks.
        /// @param frameEnd Frame dispatcher retaining the update callback.
        /// @param input Optional keyboard input for flight.
        /// @param controls Optional input capture and mouse source.
        /// @param held Predicate reporting when a scene needs input.
        MissionTools(bjit::guest::Machine& machine, ui::FrameEnd& frameEnd, runner::Input* input, input::Controls* controls, std::function<bool()> held);
        /// Keeps the frame callback bound to a single instance.
        MissionTools(const MissionTools&) = delete;
        /// Keeps the frame callback bound to a single instance.
        MissionTools& operator=(const MissionTools&) = delete;

        /// Gives access to the mission view.
        ///
        /// @return The owned flight controller.
        FreeCamera& GetCamera() noexcept
        {
            return camera;
        }

        /// Gives access to local character commands.
        ///
        /// @return The owned player controller.
        PlayerDirector& GetPlayer() noexcept
        {
            return player;
        }

        /// Gives access to commands for squad and enemy characters.
        ///
        /// @return The owned AI controller.
        EnemyDirector& GetEnemies() noexcept
        {
            return enemies;
        }

    private:
        CharacterPlacement placement; ///< Shared placement block for player and AI commands.
        FreeCamera camera;            ///< Controls the world view independently of the player.
        PlayerDirector player;        ///< Applies player overrides at frame end.
        EnemyDirector enemies;        ///< Maintains overrides for active AI slots.
        /// Last, so that the hooks go before what they run.
        hooks::OwnedHookGroup hooks;
    };
}
