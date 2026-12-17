#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Lets a level's load take several steps a frame, logging a missing target.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK takes one step a frame, most of which only start or check a file, so the display's rate set the
    ///       length of a load. The release of the previous level keeps its pace: it counts frames until the GPU is
    ///       done with its textures (0x13F0EC).
    FOUNDRY_API void LoadLevelsWithoutFrames(HookGroup& hooks);
}
