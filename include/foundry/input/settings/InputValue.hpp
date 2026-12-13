#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace foundry::input
{
    /// One of the input settings: its name, its default, and how the options menu shows and steps it.
    struct FOUNDRY_API InputValue
    {
        /// Interpretation of stored values and menu steps.
        enum class Format
        {
            /// A float, 1 the game's own; shown from 0.1 to 20.0 in tenths, a fiftieth apart.
            Sensitivity,
            /// On or off.
            Toggle,
            /// The share of the sticks' travel that does nothing, 0 the game's own.
            DeadZone,
            /// Percent, from Minimum to Maximum, Increment apart.
            Percent
        };

        /// Default ignored fraction of stick travel.
        ///
        /// @note BLACK applies its own dead zone to incoming axes. MoveDeadZone accounts for that second mapping.
        static constexpr double RetailDeadZone = .2;

        std::string_view Name;           ///< Persisted key within the input section.
        double Default = 0.;             ///< Value used on reset or invalid numeric input.
        Format Display = Format::Toggle; ///< Selects validation, formatting and stepping behavior.
        std::int32_t Minimum = 0;        ///< Lower endpoint of the percentage menu.
        std::int32_t Maximum = 0;        ///< Upper endpoint of the percentage menu.
        std::int32_t Increment = 0;      ///< Percentage points between choices.

        /// Normalizes a stored value for its format.
        ///
        /// @param value Raw number read from settings.
        /// @return Validated value or the default for nonfinite input or a percentage outside zero through
        ///         Maximum.
        double Validate(double value) const noexcept;

        /// Formats the value and wraps menu steps at the endpoints.
        ///
        /// @param value Value updated in place, including sensitivity quantization.
        /// @param step Signed number of steps, zero for display alone.
        /// @return Menu text after stepping.
        std::string Describe(double& value, std::int32_t step) const;
    };
}
