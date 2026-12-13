#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    class FilmUpdate;

    /// Installs fractional timing for Flash updates if the menu step matches.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note The front end's Flash menus advance by the whole milliseconds of the front end's step, its fraction
    ///       dropped: a thirtieth lost a third of a millisecond, and above the console's frame rate the menus
    ///       slowed down, at hundreds of frames a second to a stop. They now advance by the real time since the
    ///       last update, at most a thirtieth, with the fraction carried over. Needs the frame clock.
    FOUNDRY_API void TimeMenusInFrameTime(HookGroup& hooks);

    /// Registers an adjustment that preserves the film cadence as frame duration changes.
    ///
    /// @param films Shared dispatcher to retain the timing callback.
    /// @note A film keeps the frame length and clock step the game had when it started, which with the frame
    ///       clock is that one frame's: films played too fast or too slow. They now keep the console's frame
    ///       length and step their clock by the game's, frame by frame. Needs the frame clock.
    FOUNDRY_API void TimeFilmsInFrameTime(FilmUpdate& films);
}
