#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Shortens timed profile messages while retaining the wait for active work if all message sites match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK holds each profile message, such as the one for a save, 3.2 seconds, the time a save took on
    ///       the console's hard disk; here saves take none, and the game waited on the message. Messages now hold
    ///       a second, and a message does not end while the save it reports is still being written.
    FOUNDRY_API void ShortenProfileMessages(HookGroup& hooks);
}
