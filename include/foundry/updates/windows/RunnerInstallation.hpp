#pragma once

#include <foundry/Export.hpp>

namespace runner
{
    struct Launch;
}

namespace foundry::updates
{
    /// Receives a verified handoff before the game picker or title starts.
    /// @param launch Context describing this process and its selected bundled runtime.
    /// @return True only for the short-lived staged process, which exits after launching the installed copy.
    FOUNDRY_API bool FinishWindowsUpdate(const runner::Launch& launch);
}
