#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Replaces World::WaitForLoader with an immediate return, logging a missing target.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK ends each frame by giving its other threads the console's one processor: while it waits for
    ///       its loader, by sleeping 16 or 6 milliseconds, and otherwise a millisecond every third frame. The
    ///       game's threads have processors of their own here, and the sleeps only cost the frames their time;
    ///       the wait now returns at once.
    FOUNDRY_API void SkipLoaderWait(HookGroup& hooks);
}
