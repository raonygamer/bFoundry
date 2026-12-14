#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    class RagdollPresentation;

    /// Schedules whole rigid body updates on the level clock.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @param presentation Owner of the draw buffers, retained until after the hooks are removed.
    /// @note Install after FrameClock. The level timer advances by at most one retail interval per update.
    FOUNDRY_API void SchedulePhysics(HookGroup& hooks, RagdollPresentation& presentation);

    /// Adapts motion and lifetime counters if all debris sites match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note Shards and debris move, spin and expire per step the same way, and do so by the frame clock's time
    ///       too. Needs the frame clock.
    FOUNDRY_API void StepDebrisInFrameTime(HookGroup& hooks);
}
