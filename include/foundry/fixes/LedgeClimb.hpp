#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/fixes/detail/LedgeProgress.hpp>

#include <array>
#include <cstdint>

namespace black
{
    struct Character;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// A player's return path over ledges already descended during this mission.
    ///
    /// @note The local player gets one automatically. An authoritative partner controller
    ///       may own one per player. Do not call for spectators, replicated poses or AI.
    class FOUNDRY_API LedgeClimb
    {
    public:
        /// Adds the local controller's movement filter.
        ///
        /// @param hooks Registrations owned for the lifetime of the title.
        static void Install(HookGroup& hooks);

        /// Offers the requested movement to the character's normal collision solver.
        ///
        /// @param body Character under player control. A climb also sets its signed rise rate.
        /// @param move Physical movement direction before scaling by speed and elapsed time.
        /// @param speed Controller speed in metres per second.
        /// @note Call on the title thread once after assigning the player's movement and
        ///       recording any animation direction. USA 0x1F0AA0 scales this vector, then
        ///       0x1F0AD4 adds the character's current vertical velocity.
        void Update(black::Character& body, std::array<float, 4>& move, float speed) noexcept;

        /// Forgets previous crossings. Call when a player leaves or changes control of a body.
        void Reset() noexcept;

    private:
        GPointer<const black::Character> actor;              ///< Last observed body, compared only by identity.
        std::uint64_t key = 0;                               ///< Reuse of a body by a different actor clears its history.
        std::array<float, 4> previous = {};                  ///< Last observed feet, used to reject discontinuous movement.
        std::array<detail::LedgeProgress, 4> crossings = {}; ///< Independent descents within a mission.
    };
}
