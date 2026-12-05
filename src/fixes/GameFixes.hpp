#pragma once

#include "hooks/OwnedHookGroup.hpp"

namespace blackout::fixes
{
    // What BLACK assumed of the console that does not hold here, fixed in its code: placed
    // as it is made, before the title runs, and removed as it is destroyed, once the title
    // has stopped. Each fix checks the game's code where it changes it, and is left out
    // where the code differs.
    class GameFixes
    {
    public:
        // With consoleTiming, the game keeps the console's 30 frames a second and its steps
        // of a thirtieth, and only the fixes that do not depend on the frame rate apply.
        GameFixes(bjit::Recompiler& recompiler, bool consoleTiming);

        // Whether the game's clock follows the time frames take, so that the game may run
        // at the display's rate rather than the console's.
        bool frameTime() const noexcept
        {
            return m_FrameTime;
        }

    private:
        hooks::OwnedHookGroup m_Hooks;
        bool m_FrameTime = false;
    };
}
