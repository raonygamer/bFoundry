#pragma once

#include <foundry/Export.hpp>

#include <cstdint>

/// Profile brightness controlled by MONITOR in place of PICTURE SETUP.
///
/// @note Run on the title thread. BLACK stores brightness with profile options and uses it to build the display
///       gamma ramp.
namespace foundry::display::brightness
{
    inline constexpr std::int32_t Default = 0; ///< Reset percentage and fallback for nonfinite levels.
    inline constexpr std::int32_t Step = 5;    ///< Percentage points per menu step.

    /// Reads the current game brightness.
    ///
    /// @return Rounded percentage from 0 to 100, or -1 before the game has options.
    FOUNDRY_API std::int32_t GetPercent() noexcept;
    /// Updates profile, PICTURE SETUP and any live display when game options exist.
    ///
    /// @param percent Requested brightness clamped to 0 through 100.
    FOUNDRY_API void SetPercent(std::int32_t percent) noexcept;
}
