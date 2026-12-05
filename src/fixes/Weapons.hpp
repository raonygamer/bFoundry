#pragma once

namespace blackout
{
    class GSymbolTable;
    class HookGroup;
}

namespace blackout::fixes
{
    // BLACK's weapons recoil, sway and zoom by a share of the way each step, and wait
    // between shots in whole steps of a thirtieth: above the console's frame rate they
    // settled faster and fired early. Their easing now follows the frame clock, and their
    // waits keep the console's cadence, as does a reload's blur. Needs the frame clock.
    void timeWeaponsInFrameTime(HookGroup& hooks, const GSymbolTable& symbols);

    // The player's running speed per step, likewise. Needs the frame clock.
    void movePlayerInFrameTime(HookGroup& hooks);
}
