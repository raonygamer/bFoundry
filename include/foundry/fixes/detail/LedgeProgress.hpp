#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstdint>

namespace foundry::fixes::detail
{
    /// A measured opening and its approach from below. All distances are in metres.
    struct Ledge
    {
        std::array<float, 3> Lip;     ///< Centre of the upper edge.
        std::array<float, 2> Toward;  ///< Unit XZ vector pointing uphill.
        float Floor;                  ///< Feet height at the lower wall.
        float HalfWidth;              ///< Reach along the open face from its centre.
        float Depth;                  ///< Projected length of rubble extending beyond the lip.
        std::array<float, 2> Descent; ///< Signed lateral limits of the connected upper edge.
        bool Overhead = false;        ///< Open underneath. Require looking up and rising within the opening.
    };

    /// Character state just before the normal velocity integration.
    struct Approach
    {
        std::array<float, 4> Feet;     ///< Current position.
        std::array<float, 4> Previous; ///< Previous sample for this player.
        float Diameter;                ///< Width of the character's collider.
        float VerticalSpeed;           ///< Gravity term the game will add.
        float Speed;                   ///< Scale the game applies to physical movement.
        float Seconds;                 ///< Duration of this step.
        float LookUp = 0;              ///< Vertical component of the character's view direction.
    };

    /// Progress at one physical drop, tied to one load of its supporting terrain.
    class FOUNDRY_API LedgeProgress
    {
    public:
        /// Tracks a descent and adjusts a sustained return attempt at that ledge.
        ///
        /// @param ledge Bounds of the surveyed opening.
        /// @param load Generation of the resident terrain, or zero when unavailable.
        /// @param approach Player state. Updates the signed rise rate during an ascent.
        /// @param move Requested direction, unchanged outside a climb.
        void Update(const Ledge& ledge, std::uint64_t load, Approach& approach, std::array<float, 4>& move) noexcept;

    private:
        std::uint64_t generation = 0; ///< Identity retained across bank handovers.
        float pressure = 0;           ///< Time spent pressing into the face.
        float elapsed = 0;            ///< Duration of the current ascent.
        bool above = false;           ///< Observed the player on the upper landing.
        bool descended = false;       ///< A continuous descent connected both landings.
    };
}
