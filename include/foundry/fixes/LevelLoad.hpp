#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Leaves loading screens in the main loop paced by the presentation limit in frame time mode.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    FOUNDRY_API void PaceLoadingScreens(HookGroup& hooks);

    /// Lets a level's load take several steps a frame, logging a missing target.
    ///
    /// @param hooks Group retaining the installed hooks until teardown.
    /// @note BLACK takes one step a frame, most of which only start or check a file, so the display's rate set the
    ///       length of a load. The sound streams take their turn between the steps too: the level's sound setup
    ///       (0x155FE0) reads its files and the first part of each group of sounds one at a time through them, and
    ///       waited three frames for each. The release of the previous level keeps its pace: it counts frames until the GPU is
    ///       done with its textures (0x13F0EC).
    FOUNDRY_API void LoadLevelsWithoutFrames(HookGroup& hooks);
}
