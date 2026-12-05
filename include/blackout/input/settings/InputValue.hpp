#pragma once

#include <blackout/Export.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace blackout::input
{
    // One of the input settings: its name, its default, and how the options menu shows and
    // steps it.
    struct BLACKOUT_API InputValue
    {
        enum class Format
        {
            // A float, 1 the game's own; shown from 0.1 to 20.0 in tenths, a fiftieth apart.
            Sensitivity,
            // On or off.
            Toggle,
            // The share of the sticks' travel that does nothing, 0 the game's own.
            DeadZone,
            // Percent, from Minimum to Maximum, Increment apart.
            Percent
        };

        // The game's own dead zone, which it applies to the sticks itself.
        static constexpr double RetailDeadZone = .2;

        std::string_view Name;
        double Default = 0.;
        Format Display = Format::Toggle;
        std::int32_t Minimum = 0;
        std::int32_t Maximum = 0;
        std::int32_t Increment = 0;

        // value, as read, made one this can hold.
        double validate(double value) const noexcept;

        // Steps value step times, wrapping around, and returns it as the menu shows it.
        std::string describe(double& value, std::int32_t step) const;
    };
}
