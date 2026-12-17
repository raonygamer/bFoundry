#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Ends timed profile messages as soon as their work is done if all message sites match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK holds each profile message, such as the one for a save, 3.2 seconds, the time a save took on
    ///       the console's hard disk; here saves take almost none, and the game waited on the message. A message
    ///       now lasts while the work it reports runs. Messages that wait for an answer have no timer.
    FOUNDRY_API void ShortenProfileMessages(HookGroup& hooks);
}
