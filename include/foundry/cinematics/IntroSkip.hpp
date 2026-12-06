#pragma once

#include <foundry/Export.hpp>

namespace foundry::fixes
{
    class FilmUpdate;
}

namespace foundry::cinematics
{
    // While set to, ends the films the game opens with, the publishers' logos (LO_) and the
    // introduction (02_), as soon as they start, as a press would. The menus' looping
    // backgrounds are left to play, through films; false where it cannot be.
    FOUNDRY_API bool skipIntros(fixes::FilmUpdate& films);

    // Whether the intros are skipped from now on. Thread-safe.
    FOUNDRY_API void setSkipIntros(bool skipping) noexcept;
    FOUNDRY_API bool skipsIntros() noexcept;
}
