#pragma once

#include <blackout/Export.hpp>

namespace blackout::fixes
{
    class FilmUpdate;
}

namespace blackout::cinematics
{
    // While set to, ends the films the game opens with, the publishers' logos (LO_) and the
    // introduction (02_), as soon as they start, as a press would. The menus' looping
    // backgrounds are left to play, through films; false where it cannot be.
    BLACKOUT_API bool skipIntros(fixes::FilmUpdate& films);

    // Whether the intros are skipped from now on. Thread-safe.
    BLACKOUT_API void setSkipIntros(bool skipping) noexcept;
    BLACKOUT_API bool skipsIntros() noexcept;
}
