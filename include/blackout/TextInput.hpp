#pragma once

namespace blackout
{
    // The window supplies UTF-16 code units in delivery order while capture is active.
    struct TextInput
    {
        void (*Capture)(bool enabled);
        bool (*Read)(char16_t* unit);

        void capture(bool enabled) const
        {
            Capture(enabled);
        }

        bool read(char16_t& unit) const
        {
            return Read(&unit);
        }
    };

    inline constexpr char TextInputService[] = "input.text.1";
}
