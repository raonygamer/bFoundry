#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Adapts rigid body motion and solver corrections if all required instructions match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK's dynamics keep motion per step of a thirtieth of a second: velocities, gravity, damping,
    ///       limits, joint correction and the count toward rest all assume it. The world now steps by the frame
    ///       clock's time, its bodies' motion rescaled when the step changes, and what the solver applies once a
    ///       step is scaled to the step's share. Needs the frame clock.
    FOUNDRY_API void StepPhysicsInFrameTime(HookGroup& hooks);

    /// Adapts motion and lifetime counters if all debris sites match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note Shards and debris move, spin and expire per step the same way, and do so by the frame clock's time
    ///       too. Needs the frame clock.
    FOUNDRY_API void StepDebrisInFrameTime(HookGroup& hooks);
}
