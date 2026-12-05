#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/dualsense/TriggerProfile.hpp>

namespace blackout::input
{
    // A port's triggers as the weapon in hand reads them: pressed once pulled to their point,
    // and, as set, only once the trigger reports its wall reached; the aim trigger's pull
    // gives the zoom.
    class BLACKOUT_API TriggerGate
    {
    public:
        // feedback is the controller's trigger feedback bits, 0 without effects.
        AimPressure filter(const GamepadSample& sample, std::int32_t weapon, const TriggerProfile& profile, std::uint32_t feedback, std::uint8_t& left, std::uint8_t& right, TriggerGauges& gauges);

    private:
        float zoom(std::int32_t raw, std::int32_t weapon) const;

        std::int32_t m_Weapon = -1;
        std::int32_t m_AimOrigin = 0;
        std::array<char, 2> m_Sources = {};
        std::array<bool, 2> m_Pressed = {};
    };
}
