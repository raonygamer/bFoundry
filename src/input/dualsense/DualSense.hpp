#pragma once
#include "TriggerProfile.hpp"
#include <cstdint>

namespace input
{
    class DualSense
    {
    public:
        static void resistance(uint8_t* out, int strength, int point, AimMode mode);
        static void fireEffect(uint8_t* out, const TriggerProfile& profile, bool firing, bool heldPastBreak);
    };
}
