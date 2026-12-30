#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/events/Event.hpp>

namespace foundry::game
{
    /// A campaign authority is about to integrate one player's horizontal input.
    /// @note Published on the title thread. Listeners may adjust the speed limit.
    ///       The authority bounds that result and still owns acceleration, contacts and gravity.
    struct PlayerMovementBuilding final : events::EventOf<PlayerMovementBuilding>
    {
        static constexpr std::string_view Name = "foundry.game.player_movement.building"; ///< SDK event name.

        Identifier Context;           ///< Network context simulating the player.
        std::uint64_t Connection = 0; ///< Direct connection within that context.
        std::uint32_t Placement = 0;  ///< Deployment or recovery serial.
        float Delta = 0.f;            ///< Authoritative simulation seconds.
        float Forward = 0.f;          ///< Signed forward stick input.
        float Strafe = 0.f;           ///< Signed rightward stick input.
        bool Crouched = false;        ///< The player wants a low stance.
        bool Aiming = false;          ///< Sight or scope requested.
        bool Busy = false;            ///< Hands occupied by an action or equipment transition.
        float Limit = 0.f;            ///< Maximum travel in metres per second.
    };
}
