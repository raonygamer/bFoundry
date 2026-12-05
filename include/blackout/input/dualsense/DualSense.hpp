#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/dualsense/TriggerProfile.hpp>

#include <cstdint>

namespace blackout::input
{
    // The DualSense's trigger effects, as its effects report lays out each trigger's: a mode,
    // then its parameters.
    class BLACKOUT_API DualSense
    {
    public:
        // A wall from point, in percent of the travel, at strength percent, shaped by mode.
        static void resistance(std::uint8_t* effect, std::int32_t strength, std::int32_t point, AimMode mode);
        // The fire trigger's effect: its kick or vibration as the weapon fires, otherwise its
        // wall.
        static void fireEffect(std::uint8_t* effect, const TriggerProfile& profile, bool firing, bool heldPastBreak);
    };
}
