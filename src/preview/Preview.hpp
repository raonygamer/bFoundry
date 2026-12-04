#pragma once
#include <blackout/ModAPI.hpp>

namespace preview
{
    // Where the menu has opened the window, across the view as fractions of its width.
    struct Opening
    {
        float Left, Right;         // as it stands
        float FullLeft, FullRight; // and once open
        float Open;                // 0 closed to 1 open
        bool WorldBehind;          // the game's own world is drawn behind the window, and is its first view
    };

    // The window the GRAPHICS pages show a level in. The menu says on the game thread where it is; the window is
    // drawn on the presentation thread.
    class Preview
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();
        // once a menu draw, while the window is there
        static void show(const Opening& opening);
        // lets the window and what it holds go
        static void hide();
        // the next of the views
        static void advance();
    };
}
