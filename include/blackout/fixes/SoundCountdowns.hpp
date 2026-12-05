#pragma once

#include <blackout/Export.hpp>

namespace blackout
{
    class HookGroup;
}

namespace blackout::fixes
{
    // BLACK's sound update counts its sounds' delays down by a frame each frame, which ran
    // them short above the console's frame rate. They now count down once a console frame.
    // Needs the frame clock.
    BLACKOUT_API void countSoundsInConsoleFrames(HookGroup& hooks);
}
