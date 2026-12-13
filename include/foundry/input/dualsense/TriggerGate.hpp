#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

namespace foundry::input
{
    // A port's triggers as the weapon in hand reads them: pressed once pulled to their point,
    // and, as set, only once the trigger reports its wall reached; the aim trigger's pull
    // gives the zoom.
    class FOUNDRY_API TriggerGate
    {
    public:
        // feedback is the controller's trigger feedback bits, 0 without effects.
        AimPressure Filter(const GamepadSample& sample, std::int32_t weaponID, const TriggerProfile& profile, std::uint32_t feedback, std::uint8_t& left, std::uint8_t& right, TriggerGauges& gauges);

    private:
        float Zoom(std::int32_t raw, std::int32_t weaponID) const;

        std::int32_t weapon = -1;
        std::int32_t aimOrigin = 0;
        std::array<char, 2> sources = {};
        std::array<bool, 2> pressed = {};
    };
}
