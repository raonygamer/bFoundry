#pragma once

namespace blackout
{
    struct WindowPointer
    {
        void (*SetMenuMode)(bool);
        bool (*ReadVisible)(float&, float&, bool&);
        int (*TakeWheel)();

        void setMenuMode(bool active) const
        {
            SetMenuMode(active);
        }

        bool readVisible(float& x, float& y, bool& held) const
        {
            return ReadVisible(x, y, held);
        }

        int takeWheel() const
        {
            return TakeWheel();
        }
    };

    inline constexpr char WindowPointerService[] = "input.pointer.window.1";
}
