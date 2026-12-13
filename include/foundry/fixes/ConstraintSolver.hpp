#pragma once

#include <foundry/black/Constraints.hpp>

#include <span>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Applies the world's prepared rows directly to its response pool.
    ///
    /// @param responses Body responses indexed by the anchors' IDs. All active IDs must belong to the pool.
    /// @param contacts Contact rows after preparation, in collision order.
    /// @param joints Active joint rows in list order.
    /// @param iterations Number of passes. The title always executes at least one.
    /// @note 0x76F60–0x7753D process contacts before joints on every pass. The game reads both the final
    ///       impulses and the body responses after the solve.
    FOUNDRY_API void SolveConstraints(black::BodyResponse* responses, std::span<black::ContactConstraint> contacts, std::span<black::JointConstraint> joints, std::uint32_t iterations) noexcept;

    /// Replaces contact preparation and the three constraint loops if the running title has the expected solver.
    ///
    /// @param hooks Owns the replacements for this session.
    FOUNDRY_API void InstallConstraintSolver(HookGroup& hooks);
}
