#pragma once

#include <foundry/black/Constraints.hpp>

#include <optional>

namespace foundry::fixes
{
    /// Builds a solver row using the geometry and material supplied by collision detection.
    ///
    /// @param contact Original contact, including the two body addresses preserved in the result.
    /// @param a Body at the first contact point.
    /// @param b Body at the second contact point. At least one body must be active.
    /// @return A constraint with the active body first and a zero accumulated impulse.
    /// @note 0x7AFE0 reads the two bodies without changing them. Addresses are retained as opaque
    ///       words so the same arithmetic can be used on captured contacts without a guest mapping.
    ///       With B active alone, 0x7B618–0x7B69D flip the normal and tangent, preserving the bitangent.
    FOUNDRY_API black::ContactConstraint PrepareContact(const black::PhysicsContact& contact, const black::PhysicsBody& a, const black::PhysicsBody& b) noexcept;

    /// Prepares independent velocity and penetration targets for the same normal.
    ///
    /// @param contact Original collision geometry.
    /// @param a Body at the first contact point.
    /// @param b Body at the second contact point.
    /// @param share Step in retail intervals for split impulses, or empty for the original solve.
    /// @return Motion and correction constraints sharing the original contact layout.
    FOUNDRY_API black::ContactConstraint PrepareContact(const black::PhysicsContact& contact, const black::PhysicsBody& a, const black::PhysicsBody& b, std::optional<float> share) noexcept;

    /// Prepares a contact after motion prediction.
    ///
    /// @param contact Original collision geometry.
    /// @param a Body at the first contact point.
    /// @param b Body at the second contact point.
    /// @param share Duration in retail intervals, or empty for original timing.
    /// @param gravity Vertical gravity already included in active bodies' predicted motion.
    /// @return Motion and correction constraints sharing the original contact layout.
    FOUNDRY_API black::ContactConstraint PrepareContact(const black::PhysicsContact& contact, const black::PhysicsBody& a, const black::PhysicsBody& b, std::optional<float> share, float gravity) noexcept;
}
