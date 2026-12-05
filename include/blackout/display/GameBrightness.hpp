#pragma once

#include <blackout/Export.hpp>

#include <cstdint>

// The brightness of the game's PICTURE SETUP, which MONITOR sets in its place. The game
// keeps it with the profile's options and builds the display's gamma ramp from it, so the
// value stays the game's own. On the title's thread.
namespace blackout::display::brightness
{
    inline constexpr std::int32_t Default = 0;
    inline constexpr std::int32_t Step = 5;

    // From 0 to 100, or -1 before the game has its options.
    BLACKOUT_API std::int32_t percent() noexcept;
    // Sets it, clamped, where the game has its options.
    BLACKOUT_API void setPercent(std::int32_t percent) noexcept;
}
