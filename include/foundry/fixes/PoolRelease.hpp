#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Lets the disc thread empty a memory pool once the frames that may use it are drawn, if its wait matches.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note Before it reads a file into a pool, BLACK's disc thread drops the pool's resources and waits for four
    ///       vertical blanks (0x1F40A0): two of the console's frames, after which its GPU is done with them. A
    ///       level's load empties five or six pools, a fifteenth of a second each. The wait now ends with the
    ///       frames themselves, and after four vertical blanks at most, as where no frame is shown.
    FOUNDRY_API void EmptyPoolsAfterFrames(HookGroup& hooks);
}
