#pragma once

#include <blackout/Export.hpp>

namespace blackout
{
    class GSymbolTable;
    class HookGroup;
}

namespace blackout::fixes::layout
{
    struct WeaponInstance;
}

namespace blackout::fixes
{
    // What the local player's weapon in hand does, as the weapons' timing sees it. Called on
    // the title's thread; the weapon is valid only during the call.
    class WeaponEvents
    {
    public:
        // Its zoom moves from previous to next in a step of frameShare of the console's;
        // next may be changed.
        virtual void zoom(layout::WeaponInstance& weapon, float previous, float& next, float frameShare) = 0;

        // It fired, interval seconds before it may again.
        virtual void shot(const layout::WeaponInstance& weapon, float interval) = 0;

    protected:
        ~WeaponEvents() = default;
    };

    // Sets the listener to the weapon in hand, or none. Once it returns, the one it replaced
    // is no longer called.
    BLACKOUT_API void setWeaponEvents(WeaponEvents* events);

    // BLACK's weapons recoil, sway and zoom by a share of the way each step, and wait
    // between shots in whole steps of a thirtieth: above the console's frame rate they
    // settled faster and fired early. Their easing now follows the frame clock, and their
    // waits keep the console's cadence, as does a reload's blur. Needs the frame clock.
    BLACKOUT_API void timeWeaponsInFrameTime(HookGroup& hooks, const GSymbolTable& symbols);

    // The player's running speed per step, likewise. Needs the frame clock.
    BLACKOUT_API void movePlayerInFrameTime(HookGroup& hooks);
}
