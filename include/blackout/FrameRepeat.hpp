#pragma once

namespace blackout
{
    // Leave the picture on screen as it is: the frame being drawn is not shown. Ask once for each frame to be left out.
    struct FrameRepeat
    {
        void (*Repeat)();

        void repeat() const
        {
            Repeat();
        }
    };

    inline constexpr char FrameRepeatService[] = "graphics.frame.repeat.1";
}
