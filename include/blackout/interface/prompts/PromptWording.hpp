#pragma once

#include <blackout/Export.hpp>

namespace blackout::i18n
{
    class GameText;
}

namespace blackout::input
{
    class ActiveDevice;
}

namespace blackout::interface
{
    class ControllerArtwork;

    // The game's own strings that name the console and its controller's buttons, reworded
    // for the PC: the console's hard disk is the hard disk, START is the start button of
    // the controller used or ENTER, and the confirm and back glyphs are ENTER and ESC while
    // the keyboard is used. The same IDs in each of the game's languages.
    class BLACKOUT_API PromptWording
    {
    public:
        // Binds the strings through text, which must not use them past the device and
        // artwork: false where any was bound already.
        static bool bind(i18n::GameText& text, const input::ActiveDevice& device, const ControllerArtwork& artwork);
    };
}
