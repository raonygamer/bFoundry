#pragma once

#include <blackout/Export.hpp>

namespace blackout
{
    class HookGroup;
}

namespace blackout::cinematics
{
    // While set to, ends the films the game opens with, the publishers' logos (LO_) and the
    // introduction (02_), as soon as they start, as a press would. The menus' looping
    // backgrounds are left to play. Places its hook where the game's code is as it
    // expects; false where it is not.
    BLACKOUT_API bool skipIntros(HookGroup& hooks);

    // Whether the intros are skipped from now on. Thread-safe.
    BLACKOUT_API void setSkipIntros(bool skipping) noexcept;
    BLACKOUT_API bool skipsIntros() noexcept;
}
