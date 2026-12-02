#pragma once

namespace blackout
{
    // Register under InputCapturePrefix followed by the module ID. Key and Motion
    // consume an event by returning true. Keyboard rebinding takes precedence.
    struct InputCapture
    {
        bool (*Key)(int virtualKey, bool repeated);
        bool (*Motion)(int relativeX, int relativeY);
        bool (*BlocksGame)();
        bool (*ShowsCursor)();

        bool key(int virtualKey, bool repeated) const
        {
            return Key && Key(virtualKey, repeated);
        }

        bool motion(int relativeX, int relativeY) const
        {
            return Motion && Motion(relativeX, relativeY);
        }

        bool blocksGame() const
        {
            return BlocksGame && BlocksGame();
        }

        bool showsCursor() const
        {
            return ShowsCursor && ShowsCursor();
        }
    };

    inline constexpr char InputCapturePrefix[] = "input.capture.";
}
