#pragma once

#include <blackout/Export.hpp>

namespace blackout
{
    class HookGroup;
}

namespace blackout::fixes
{
    class FilmUpdate;

    // The front end's Flash menus advance by the whole milliseconds of the front end's
    // step, its fraction dropped: a thirtieth lost a third of a millisecond, and above
    // the console's frame rate the menus slowed down, at hundreds of frames a second to
    // a stop. They now advance by the real time since the last update, at most a
    // thirtieth, with the fraction carried over. Needs the frame clock.
    BLACKOUT_API void timeMenusInFrameTime(HookGroup& hooks);

    // A film keeps the frame length and clock step the game had when it started, which
    // with the frame clock is that one frame's: films played too fast or too slow. They
    // now keep the console's frame length and step their clock by the game's, frame by
    // frame. Needs the frame clock.
    BLACKOUT_API void timeFilmsInFrameTime(FilmUpdate& films);
}
