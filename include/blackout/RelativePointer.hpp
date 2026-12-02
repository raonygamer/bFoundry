#pragma once
#include <cstdint>

namespace blackout
{
    struct RelativePointer
    {
        bool (*Take)(std::int32_t&, std::int32_t&);
        bool (*Blocked)();

        // Request relative input and consume accumulated device counts. The first poll
        // after a lapse discards stale motion. An idle mouse can return false.
        bool take(std::int32_t& x, std::int32_t& y) const
        {
            return Take(x, y);
        }

        bool blocked() const
        {
            return Blocked();
        }
    };

    inline constexpr char RelativePointerService[] = "input.pointer.relative.1";
}
