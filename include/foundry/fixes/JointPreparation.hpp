#pragma once

#include <foundry/black/Constraints.hpp>

#include <optional>

namespace foundry::fixes
{
    /// Per-active-link pose bounds and accumulated impulses. The axes and effective masses
    /// are shared with the velocity row. No extra fields are stored in title memory.
    struct JointCorrection
    {
        black::Vector4 LinearLow;      ///< Lower translation target.
        black::Vector4 LinearHigh;     ///< Upper translation target.
        black::Vector4 AngularLow;     ///< Lower rotation target.
        black::Vector4 AngularHigh;    ///< Upper rotation target.
        black::Vector4 LinearImpulse;  ///< Accumulated position correction.
        black::Vector4 AngularImpulse; ///< Accumulated orientation correction.
    };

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

        /// Separates existing anchor and limit errors from relative motion.
        ///
        /// @param a First body.
        /// @param b Second body.
        /// @param frames Local anchor positions and orientations.
        /// @param limits Motion ranges and swing and twist modes.
        /// @param share Step duration in console steps, or empty to use the original arithmetic.
        /// @param correction Extra bounds before mass scaling, or null for the original coupled rows.
        /// @param finiteRotation Solve violations on the rotation arc. False replays the first split solver.
        /// @return The six bounds and their world axes.
        static JointCoordinates Compute(const black::PhysicsBody& a, const black::PhysicsBody& b, const black::JointFrames& frames, const black::JointLimits& limits, std::optional<float> share, JointCorrection* correction, bool finiteRotation = true) noexcept;

        /// Scales and packs the coordinates into the solver's projection and response columns.
        ///
        /// @param row Destination in the active pool. Fixed bodies retain unused columns.
        /// @param a First body at the pose used by Compute.
        /// @param b Second body at the pose used by Compute.
        /// @param source Original link retained for post-processing, never dereferenced.
        /// @param flags Link flags carried with the participation bit.
        void Write(black::JointConstraint& row, const black::PhysicsBody& a, const black::PhysicsBody& b, black::GPointer<black::PhysicsJoint> source, std::uint32_t flags) const noexcept;

        /// Packs the motion row and scales the separate pose bounds in the same body order.
        ///
        /// @param row Destination in the active pool. Fixed bodies retain unused columns.
        /// @param a First body at the pose used by Compute.
        /// @param b Second body at the pose used by Compute.
        /// @param source Original link retained for post-processing, never dereferenced.
        /// @param flags Link flags carried with the participation bit.
        /// @param correction Same optional scratch row passed to Compute. Clears its two impulse accumulators.
        void Write(black::JointConstraint& row, const black::PhysicsBody& a, const black::PhysicsBody& b, black::GPointer<black::PhysicsJoint> source, std::uint32_t flags, JointCorrection* correction) const noexcept;
    };
}
