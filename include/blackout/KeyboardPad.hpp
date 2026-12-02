#pragma once
#include <blackout/KeyboardBindings.hpp>

namespace blackout
{
    // The virtual first-port pad, including fixed menu controls and focus transitions.
    struct KeyboardPad
    {
        KeyboardSample (*Sample)(bool playing, bool menu, bool typing);
        void (*Suspend)();
        bool (*Ready)();
        void (*TapConfirm)();

        KeyboardSample sample(bool playing, bool menu, bool typing) const
        {
            return Sample(playing, menu, typing);
        }

        void suspend() const
        {
            Suspend();
        }

        bool ready() const
        {
            return Ready();
        }

        void tapConfirm() const
        {
            TapConfirm();
        }
    };

    inline constexpr char KeyboardPadService[] = "input.keyboard.pad.1";
}
