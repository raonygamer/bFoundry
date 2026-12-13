#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Serializes stream servicing with completion of its disc jobs when the routines and callback boundaries
    /// match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK's sound streams keep a slot for each file they stream, with its open, read and close states
    ///       (+0x10 to +0x12). Their servicer (0x147900) checks a slot's states, then posts a read or a close to
    ///       the disc thread's job; the disc thread finishes the job by calling its callback, which clears them:
    ///       0x141090 a read's, 0x141040 a close's, then clears the job's read flag. The console's one processor
    ///       never runs the two between a check and what follows it. Here they run at once: the servicer can see
    ///       a slot still open but no longer closing and close it again, then reopen it while that close is
    ///       pending, so the close calls the read's callback and the slot waits for it forever, and its stream, a
    ///       level's speech or the gun banks a load waits for, stops; or a read posted as the last one finishes
    ///       is dropped. The servicer and the streams' callbacks, with the disc thread's steps around them, now
    ///       run one at a time.
    FOUNDRY_API void ServiceStreamsInTurn(HookGroup& hooks);
}
