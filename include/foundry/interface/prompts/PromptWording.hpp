#pragma once

#include <foundry/Export.hpp>

namespace foundry::i18n
{
    class GameText;
}

namespace foundry::input
{
    class ActiveDevice;
}

namespace foundry::interface
{
    class ControllerArtwork;

    /// The game's own strings that name the console and its controller's buttons, reworded for the PC: the
    /// console's hard disk is the hard disk, START is the start button of the controller used or ENTER, and the
    /// confirm and back glyphs are ENTER and ESC while the keyboard is used. The same IDs in each of the game's
    /// languages.
    class FOUNDRY_API PromptWording
    {
    public:
        /// Registers independent storage and button wording substitutions.
        ///
        /// @note Keep @p device and @p artwork alive while the game text service can invoke their callbacks.
        /// @param text Service retaining the substitutions.
        /// @param device Source of keyboard activity.
        /// @param artwork Provider of the controller family's Start label.
        /// @return True if all four groups were bound. Earlier successful groups remain registered if another
        ///         fails.
        static bool Bind(i18n::GameText& text, const input::ActiveDevice& device, const ControllerArtwork& artwork);
    };
}
