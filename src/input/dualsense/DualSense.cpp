#include "DualSense.hpp"

#include <algorithm>
#include <blackout/ModAPI.hpp>

namespace input
{

    // DualSense positional feedback has ten travel zones and eight force levels.
    void DualSense::resistance(uint8_t* out, int strength, int point, AimMode mode)
    {
        if (!strength || mode == AimMode::Off)
            return;
        // Start the wall in the travel zone preceding the selected activation point.
        int start = std::clamp((point - 1) / 10, 0, 9);
        uint16_t zones = 0;
        uint32_t forces = 0;
        for (int i = 0; i < 10; ++i)
        {
            bool midpoint = mode == AimMode::Detent && i == 4;
            if (i < start && !midpoint)
                continue;
            int percent = strength;
            if (mode == AimMode::Linear)
                percent = percent * (i - start + 1) / (10 - start);
            if (mode == AimMode::Detent && !midpoint)
                percent /= 6;
            int level = std::max(1, (percent * 8 + 50) / 100);
            zones |= uint16_t(1 << i);
            forces |= uint32_t(level - 1) << (3 * i);
        }
        if (!zones)
            return;
        out[0] = 0x21;
        out[1] = uint8_t(zones);
        out[2] = uint8_t(zones >> 8);
        for (int i = 0; i < 4; ++i) out[3 + i] = uint8_t(forces >> (8 * i));
    }

    void DualSense::fireEffect(uint8_t* out, const TriggerProfile& profile, bool firing, bool heldPastBreak)
    {
        if (profile.FireShape == FireMode::Off)
            return;
        auto force = [](int percent)
        {
            return uint8_t((percent * 255 + 50) / 100);
        };
        if (firing && profile.Recoil && profile.FireShape == FireMode::Vibration)
        {
            out[0] = 0x06;
            out[1] = 15;
            out[2] = 63;
            out[3] = force(profile.Recoil);
        }
        else if (firing && profile.Recoil && profile.FireShape == FireMode::Kick)
        {
            // Move the Resistance wall forward for this shot, then release it.
            out[0] = 0x01;
            const int threshold = std::max(1, (profile.FirePoint * 255 + 99) / 100);
            out[1] = profile.CrossBreak ? uint8_t(std::max(0, threshold - 32)) : 0;
            out[2] = force(profile.Recoil);
        }
        else if (profile.Fire && !(heldPastBreak && profile.FireShape == FireMode::Kick && profile.Recoil && profile.Duration))
        {
            // The wall is felt on the pull. Once it breaks, leave the motor unloaded between kicks.
            resistance(out, profile.Fire, profile.FirePoint, AimMode::Constant);
        }
    }

}
