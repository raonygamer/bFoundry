#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Visits additional banks through the game's own AI loops. Each caller retains
    /// its registers, filtering rules, state and early exits.
    class FOUNDRY_API ActorScans
    {
    public:
        /// @return True if every loop entry, advance and exit is known to this release.
        static bool Available();

        /// @param hooks Remains active until all additional banks have been released.
        static void Install(HookGroup& hooks);
    };
}
