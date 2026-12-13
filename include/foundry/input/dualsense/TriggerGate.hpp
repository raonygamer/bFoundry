#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

namespace foundry::input
{
    /// A port's triggers as the weapon in hand reads them: pressed once pulled to their point, and, as set, only
    /// once the trigger reports its wall reached; the aim trigger's pull gives the zoom.
    class FOUNDRY_API TriggerGate
    {
    public:
        /// Applies actuation thresholds and release hysteresis, resetting state on profile, connection or binding
        /// changes.
        ///
        /// @param sample Physical port state and current bindings.
        /// @param weaponID Active profile index or -1 outside play.
        /// @param profile Threshold and feedback settings.
        /// @param feedback Wall and contact bits, zero without device feedback.
        /// @param left Left pressure converted in place for mapped actions.
        /// @param right Right pressure converted in place for mapped actions.
        /// @param gauges HUD snapshot filled from travel and actuation.
        /// @return Aim pressure and press state, with negative zoom when no trigger controls aim.
        AimPressure Filter(const GamepadSample& sample, std::int32_t weaponID, const TriggerProfile& profile, std::uint32_t feedback, std::uint8_t& left, std::uint8_t& right, TriggerGauges& gauges);

    private:
        /// Maps travel beyond initial actuation onto the game's zoom range.
        ///
        /// @param raw Raw controller pressure from 0 to 255.
        /// @param weaponID Game profile index.
        /// @return Normalized fraction with a midpoint for the two-stage scope.
        float Zoom(std::int32_t raw, std::int32_t weaponID) const;

        std::int32_t weapon = -1;         ///< Profile for which the current press state was measured.
        std::int32_t aimOrigin = 0;       ///< Raw pressure at which this pull began aiming.
        std::array<char, 2> sources = {}; ///< Last physical binding for aim and fire in that order.
        std::array<bool, 2> pressed = {}; ///< Latches used to avoid repeated transitions near a threshold.
    };
}
