#pragma once

namespace blackout
{
    class HookGroup;
    class Settings;
}

namespace blackout::display
{
    // Widens or narrows the player's view from the console's 70 degrees to the setting
    // "display.fov", from 45 to 140, and with it the frustum the game culls by and the size
    // it gives particles, so that what is in view is drawn as it should be. Aiming down a
    // sight blends back to the sight's own magnification. The weapon in hand is drawn with
    // the world's view: drawing it with a view of its own needs bRunner to draw a group of
    // the game's draws with a projection of their own, which it does not offer.
    void widenView(HookGroup& hooks, Settings& settings);
}
