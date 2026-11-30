#pragma once
#include <blackout/ModAPI.hpp>
#include "common/input/TriggerEffects.hpp"

namespace input {
class DualSense {
public:
    static bool publish(const blackout::ModAPI& api, const char* directory);
private:
    static void resistance(uint8_t* out, int strength, int point, controller::AimMode mode);
    static void fireEffect(uint8_t* out, const controller::TriggerProfile& profile, bool firing, bool heldPastBreak);
};
}
