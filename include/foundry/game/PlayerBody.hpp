#pragma once

#include <foundry/Identifier.hpp>
#include <foundry/events/Event.hpp>

namespace foundry::game
{
    /// A campaign player's current character on the simulation authority.
    /// An empty value withdraws a previous assignment.
    struct PlayerBody
    {
        std::uint64_t Player = 0;    ///< Server-owned player identity within this session, independent of seat reuse.
        std::uint64_t Character = 0; ///< Character's script object ID, independent of its pool address.
        std::uint32_t Placement = 0; ///< Deployment, regroup or recovery serial.
        std::int32_t Target = -1;    ///< Current BLACK targeting slot, negative if unassigned.

        /// @param other Another assignment for the same connection.
        /// @return Whether the player and the assignment are unchanged.
        bool operator==(const PlayerBody& other) const noexcept = default;
    };

    /// Optional notification from a campaign authority when a connection gains, changes or loses a character.
    /// @note Published on the title thread. Discard the assignment on loss of the connection or session.
    ///       Only use it for a live character matching both the script object and targeting slot.
    struct PlayerBodyChanged final : events::EventOf<PlayerBodyChanged>
    {
        static constexpr std::string_view Name = "foundry.game.player_body.changed"; ///< Shared SDK event name.

        Identifier Context;           ///< Network context issuing this assignment.
        std::uint64_t Connection = 0; ///< Direct connection in Context.
        PlayerBody Body;              ///< New assignment, empty when the body leaves play.
    };
}
