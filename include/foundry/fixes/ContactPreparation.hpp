#pragma once

#include <foundry/black/Constraints.hpp>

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
}
