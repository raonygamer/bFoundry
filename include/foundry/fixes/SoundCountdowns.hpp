#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Installs a shared timing decision for every sound delay if all sites match.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK's sound update counts its sounds' delays down by a frame each frame, which ran them short
    ///       above the console's frame rate. They now count down once a console frame. Needs the frame clock.
    FOUNDRY_API void CountSoundsInConsoleFrames(HookGroup& hooks);
}
