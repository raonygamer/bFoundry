#pragma once

#include <foundry/black/Constraints.hpp>

#include <algorithm>
#include <span>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    struct JointCorrection;

    /// @param share Duration as a fraction of the retail interval.
    /// @return Fraction of existing error to recover directly this update. Contacts and
    ///         joints must use the same time scale when they share a moving anchor.
    constexpr float PoseRecovery(float share) noexcept
    {
        // A long frame may close the entire gap, but must never push through the anchor.
        return std::min(share * 0.5f, 1.f);
    }

    /// Applies the world's prepared rows directly to its response pool.
    ///
    /// @param responses Body responses indexed by the anchors' IDs. All active IDs must belong to the pool.
    /// @param contacts Contact rows after preparation, in collision order.
    /// @param joints Active joint rows in list order.
    /// @param iterations Number of passes. The title always executes at least one.
    /// @note 0x76F60–0x7753D process contacts before joints on every pass. The game reads both the final
    ///       impulses and the body responses after the solve.
    FOUNDRY_API void SolveConstraints(black::BodyResponse* responses, std::span<black::ContactConstraint> contacts, std::span<black::JointConstraint> joints, std::uint32_t iterations) noexcept;

    /// Solves physical motion and geometric error independently on the same rows.
    ///
    /// @param responses Body response pool, indexed by the two anchors.
    /// @param contacts Contacts prepared with a step share.
    /// @param joints Prepared velocity constraints.
    /// @param corrections One set of pose bounds and impulses per joint, in active row order.
    /// @param iterations Number of passes, retaining impulses across repeated calls.
    /// @note A mismatch in link counts leaves all pools untouched.
    FOUNDRY_API void SolveSplitConstraints(black::BodyResponse* responses, std::span<black::ContactConstraint> contacts, std::span<black::JointConstraint> joints, std::span<JointCorrection> corrections, std::uint32_t iterations) noexcept;

    /// Replaces both row walkers and the three constraint loops if the running title has the expected solver.
    ///
    /// @param hooks Owns the replacements for this session.
    /// @return Whether the complete set of row walkers and solvers was available.
    FOUNDRY_API bool InstallConstraintSolver(HookGroup& hooks);
}
