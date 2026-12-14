#pragma once

#include <foundry/black/Constraints.hpp>

namespace foundry::fixes
{
    /// Timing and shared parameters for one pass over the active bodies.
    struct FOUNDRY_API BodyIntegrator
    {
        const black::PhysicsWorld& World; ///< Owner of the active list, gravity and rest limits.
        float Share;                      ///< Step length in console steps.
        bool CountRest;                   ///< Whether a console step has elapsed for sleeping.
        bool SampleRest = true;           ///< Compare motion at consecutive rest checks. False replays the original per-update sampling.

        /// Reads the current solver timing on the title thread.
        ///
        /// @param world World at the integration boundary.
        /// @return The active timing and rest decision, or console timing for an unadjusted world.
        static BodyIntegrator Current(const black::PhysicsWorld& world) noexcept;

        /// @param world World at the solver boundary.
        /// @return Whether its step has been adjusted by the frame clock.
        static bool HasFrameTime(const black::PhysicsWorld& world) noexcept;

        /// Advances a body's pose, updates its inertia and stores motion for the next step.
        ///
        /// @param body Active body belonging to World.
        /// @param response Accumulated impulses and pose corrections, consumed and cleared.
        /// @param properties Principal moments, mass, limits and damping for this body.
        /// @note 0x77910 moves the pose before damping. Its rest test at 0x77ED7 uses capped motion.
        void Integrate(black::PhysicsBody& body, black::BodyResponse& response, const black::BodyProperties& properties) const noexcept;
    };
}
