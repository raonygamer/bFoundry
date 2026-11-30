#include "Features.hpp"
#include <blackout/ModAPI.hpp>
#include "common/input/TriggerEffects.hpp"
#include <algorithm>
namespace {
using namespace controller;
// DualSense positional feedback has ten travel zones and eight force levels.
void Resistance(uint8_t* out, int strength, int point, AimMode mode) {
    if (!strength || mode == AimMode::Off) return;
    // Start the wall in the travel zone preceding the selected activation point.
    int start = std::clamp((point - 1) / 10, 0, 9);
    uint16_t zones = 0;
    uint32_t forces = 0;
    for (int i = 0; i < 10; ++i) {
        bool midpoint = mode == AimMode::Detent && i == 4;
        if (i < start && !midpoint) continue;
        int percent = strength;
        if (mode == AimMode::Linear) percent = percent * (i - start + 1) / (10 - start);
        if (mode == AimMode::Detent && !midpoint) percent /= 6;
        int level = std::max(1, (percent * 8 + 50) / 100);
        zones |= uint16_t(1 << i);
        forces |= uint32_t(level - 1) << (3 * i);
    }
    if (!zones) return;
    out[0] = 0x21;
    out[1] = uint8_t(zones);
    out[2] = uint8_t(zones >> 8);
    for (int i = 0; i < 4; ++i) out[3+i] = uint8_t(forces >> (8*i));
}
void FireEffect(uint8_t* out, const TriggerProfile& profile, bool firing, bool held_past_break) {
    if (profile.fire_mode == FireMode::Off) return;
    auto force = [](int percent) { return uint8_t((percent * 255 + 50) / 100); };
    if (firing && profile.recoil && profile.fire_mode == FireMode::Vibration) {
        out[0] = 0x06;
        out[1] = 15;
        out[2] = 63;
        out[3] = force(profile.recoil);
    } else if (firing && profile.recoil && profile.fire_mode == FireMode::Kick) {
        // Move the Resistance wall forward for this shot, then release it.
        out[0] = 0x01;
        out[1] = 0;
        out[2] = force(profile.recoil);
    } else if (profile.fire && !(held_past_break && profile.fire_mode == FireMode::Kick && profile.recoil && profile.duration)) {
        // The wall is felt on the pull. Once it breaks, leave the motor unloaded between kicks.
        Resistance(out, profile.fire, profile.fire_point, AimMode::Constant);
    }
}
const TriggerEffects s_Effects{Resistance, FireEffect};
}
bool RegisterDualSense(const blackout::ModAPI* api, const char*) {
    return api->PublishService(api->Owner, "input.triggers.1", &s_Effects);
}
