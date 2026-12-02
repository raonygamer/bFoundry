#pragma once
#include <cstdint>

namespace blackout
{
    // Queried on the window thread when the client requests its visible pointer.
    struct WindowCursor
    {
        bool (*Apply)(std::uint32_t frameHeight);

        bool apply(std::uint32_t frameHeight) const
        {
            return Apply(frameHeight);
        }
    };

    inline constexpr char WindowCursorService[] = "window.cursor.1";
}
