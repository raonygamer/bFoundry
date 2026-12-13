#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

#include <cstdint>

namespace foundry::input
{
    /// The DualSense's trigger effects, as its effects report lays out each trigger's: a mode, then its
    /// parameters.
    class FOUNDRY_API DualSense
    {
    public:
        /// Writes ten zones of resistance, leaving the effect unchanged for zero strength or disabled mode.
        ///
        /// @param effect Writable trigger effect field in a neutral report.
        /// @param strength Maximum force percentage.
        /// @param point Percentage of travel where resistance starts.
        /// @param mode Shape across the active zones.
        static void Resistance(std::uint8_t* effect, std::int32_t strength, std::int32_t point, AimMode mode);
        /// Encodes the active pulse or resting resistance, leaving a disabled trigger neutral.
        ///
        /// @param effect Writable trigger effect field in a neutral report.
        /// @param profile Selected response settings.
        /// @param firing Whether a pulse is currently requested.
        /// @param heldPastBreak Whether the physical trigger remains past actuation.
        static void FireEffect(std::uint8_t* effect, const TriggerProfile& profile, bool firing, bool heldPastBreak);
    };
}
