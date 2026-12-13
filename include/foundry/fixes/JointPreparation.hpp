#pragma once

#include <foundry/black/Constraints.hpp>

#include <optional>

namespace foundry::fixes
{
    /// The six joint axes, anchor levers and allowable corrections before effective mass scaling.
    ///
    /// @note At 0x795A1 all coordinates have been computed in original body order. The row writer
    ///       reorders the bodies only when A is inactive.
    struct FOUNDRY_API JointCoordinates
    {
        /// Three directions in world coordinates.
        using Basis = std::array<black::Vector3, 3>;

        black::Vector3 OffsetA;     ///< First anchor about the centre of A.
        black::Vector3 OffsetB;     ///< Second anchor about the centre of B.
        Basis Linear;               ///< Translation axes.
        Basis Angular;              ///< Twist and swing axes.
        black::Vector3 LinearLow;   ///< Minimum linear corrections.
        black::Vector3 LinearHigh;  ///< Maximum linear corrections.
        black::Vector3 AngularLow;  ///< Minimum angular corrections.
        black::Vector3 AngularHigh; ///< Maximum angular corrections.

        /// Computes the coordinates from a joint's local frames and the two incoming poses.
        ///
        /// @param a First body.
        /// @param b Second body.
        /// @param frames Local anchor positions and orientations.
        /// @param limits Motion ranges and swing and twist modes.
        /// @param share Step duration in console steps, or empty to use the original arithmetic.
        /// @return The six bounds and their world axes.
        static JointCoordinates Compute(const black::PhysicsBody& a, const black::PhysicsBody& b, const black::JointFrames& frames, const black::JointLimits& limits, std::optional<float> share) noexcept;

        /// Scales and packs the coordinates into the solver's projection and response columns.
        ///
        /// @param row Destination in the active pool. Fixed bodies retain unused columns.
        /// @param a First body at the pose used by Compute.
        /// @param b Second body at the pose used by Compute.
        /// @param source Original link retained for post-processing, never dereferenced.
        /// @param flags Link flags carried with the participation bit.
        void Write(black::JointConstraint& row, const black::PhysicsBody& a, const black::PhysicsBody& b, black::GPointer<black::PhysicsJoint> source, std::uint32_t flags) const noexcept;
    };
}
