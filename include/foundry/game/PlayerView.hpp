#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/events/Event.hpp>

namespace foundry::game
{
    /// A campaign provider publishes this on the title thread while constructing a player's view.
    /// Listeners can adjust the eye and its basis using local simulation data. The provider owns
    /// validation and commits the result before running actions that use the view.
    struct PlayerViewBuilding final : events::EventOf<PlayerViewBuilding>
    {
        static constexpr std::string_view Name = "foundry.game.player_view.building"; ///< Shared SDK event name.

        Identifier Context;             ///< Network context owning this view, empty for a local view.
        std::uint64_t Connection = 0;   ///< Direct connection serial within Context, zero for the local player.
        std::uint32_t Placement = 0;    ///< Changes on discontinuities such as deployment and recovery.
        float Delta = 0.f;              ///< Simulation seconds for this step.
        bool Aiming = false;            ///< The player is using the sights this step.
        black::CameraMatrix Frame = {}; ///< World-space view, valid only for this dispatch.
    };
}
