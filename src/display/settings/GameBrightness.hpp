#pragma once

namespace display
{
    // The brightness of the title menu's picture setup, moved to MONITOR. The game keeps it with the profile's
    // options and builds the display's gamma ramp from it, so the value stays the game's own.
    class GameBrightness
    {
    public:
        static constexpr int Default = 0, Step = 5;

        // from 0 to 100, or -1 before the game has its options
        static int percent();
        static void set(int percent);
    };
}
