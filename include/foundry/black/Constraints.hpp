#pragma once

#include <foundry/black/Physics.hpp>

/// @file
/// Prepared constraint pools in BLACK's USA physics world.

namespace black
{
    /// Per-body corrections shared by all constraint rows until integration clears them at 0x77F3E.
    struct BodyResponse
    {
        Vector4 Linear;   ///< Motion carried to the next step after damping and limits.
        Vector4 Position; ///< Translation applied to this pose alone.
        Vector4 Angular;  ///< Angular motion carried to the next step.
        Vector4 Rotation; ///< Rotation applied to this pose alone.
    };

    /// Lever arm and index into the world's response pool, packed by the row builders.
    struct ConstraintAnchor
    {
        Vector3 Offset;       ///< Vector from the body's centre to the constraint in world axes.
        std::uint32_t BodyID; ///< Response index, independent of the order of the body list.
    };

    /// First column with the participation flag in the fourth word.
    struct ConstraintDirection
    {
        Vector3 XYZ;         ///< First column.
        std::uint32_t Flags; ///< Bit zero enables the second body at 0x76FB8 and 0x77282.
    };

    /// Three packed columns used to project a response.
    struct ConstraintBasis
    {
        ConstraintDirection X; ///< First column and body participation.
        Vector4 Y;             ///< Second column.
        Vector4 Z;             ///< Third column.
    };

    /// Converts a contact impulse into angular motion for one body.
    struct ContactResponse
    {
        Vector4 Normal;    ///< Normal response, with inverse mass in W.
        Vector4 Tangent;   ///< First tangent response.
        Vector4 Bitangent; ///< Second tangent response.
    };

    /// In-place representation of a PhysicsContact after 0x7AFE0.
    ///
    /// @note 0x76F70 indexes bodies by anchor ID. 0x7708C reads the previous impulse and 0x770E2 commits it.
    struct ContactConstraint
    {
        ConstraintAnchor A;          ///< First body.
        ConstraintAnchor B;          ///< Second body, ignored if fixed.
        ConstraintBasis Projection;  ///< Maps point motion to impulse, with friction coefficients in Y.W and Z.W.
        Vector4 Impulse;             ///< Accumulated normal, two tangent and direct separation impulses.
        Vector4 Target;              ///< Prepared response before feedback from previous rows.
        std::array<Vector4, 3> Axes; ///< Contact normal and two tangent directions.
        ContactResponse First;       ///< Response added to A.
        ContactResponse Second;      ///< Response subtracted from B.
    };

    /// Linear and angular projection columns for a single joint coordinate.
    struct JointProjection
    {
        Vector4 Linear;  ///< Linear constraint coefficients and one bound in W.
        Vector4 Angular; ///< Angular constraint coefficients and the other bound in W.
    };

    /// Angular effects of the six joint impulses on one body.
    ///
    /// @note 0x77433–0x7746B assemble the final angular column from the W components of linear Y, linear Z and angular X.
    struct JointResponse
    {
        std::array<Vector4, 3> Linear;  ///< Linear impulse columns, with inverse mass in the first W.
        std::array<Vector4, 2> Angular; ///< First two angular impulse columns.
    };

    /// Prepared joint at world +0x10, with a 0x180-byte stride at 0x77520.
    struct JointConstraint
    {
        ConstraintAnchor A;                        ///< First anchor.
        ConstraintAnchor B;                        ///< Second anchor.
        std::array<JointProjection, 3> Projection; ///< Three paired columns for the six coordinates.
        Vector4 LinearImpulse;                     ///< First three impulses and the first angular bound.
        Vector4 AngularImpulse;                    ///< Last three impulses and the second angular bound.
        Vector4 AngularBounds;                     ///< Three opposite bounds and the remaining angular bound.
        ConstraintBasis Axes;                      ///< Linear impulse directions and participation flag.
        JointResponse First;                       ///< Response added to A.
        JointResponse Second;                      ///< Response subtracted from B.
    };

    static_assert(sizeof(BodyResponse) == 0x40 && offsetof(BodyResponse, Angular) == 0x20);
    static_assert(sizeof(ConstraintAnchor) == 0x10 && offsetof(ConstraintAnchor, BodyID) == 0xC);
    static_assert(sizeof(ContactConstraint) == sizeof(PhysicsContact) && offsetof(ContactConstraint, Projection) == 0x20);
    static_assert(offsetof(ContactConstraint, Impulse) == 0x50 && offsetof(ContactConstraint, Target) == 0x60);
    static_assert(offsetof(ContactConstraint, First) == 0xA0 && offsetof(ContactConstraint, Second) == 0xD0);
    static_assert(sizeof(JointConstraint) == 0x180 && offsetof(JointConstraint, LinearImpulse) == 0x80);
    static_assert(offsetof(JointConstraint, Axes) == 0xB0 && offsetof(JointConstraint, First) == 0xE0 && offsetof(JointConstraint, Second) == 0x130);
}
