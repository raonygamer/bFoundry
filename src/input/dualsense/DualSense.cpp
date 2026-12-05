#include <blackout/input/dualsense/DualSense.hpp>

#include <algorithm>

namespace blackout::input
{
    // A trigger's positional feedback has ten zones of travel and eight levels of force.
    void DualSense::resistance(std::uint8_t* effect, std::int32_t strength, std::int32_t point, AimMode mode)
    {
        if (strength == 0 || mode == AimMode::Off)
        {
            return;
        }
        // The wall starts in the zone before the point.
        const std::int32_t start = std::clamp((point - 1) / 10, 0, 9);
        std::uint16_t zones = 0;
        std::uint32_t forces = 0;
        for (std::int32_t i = 0; i < 10; i++)
        {
            const bool midpoint = mode == AimMode::Detent && i == 4;
            if (i < start && !midpoint)
            {
                continue;
            }
            std::int32_t percent = strength;
            if (mode == AimMode::Linear)
            {
                percent = percent * (i - start + 1) / (10 - start);
            }
            if (mode == AimMode::Detent && !midpoint)
            {
                percent /= 6;
            }
            const std::int32_t level = std::max(1, (percent * 8 + 50) / 100);
            zones |= static_cast<std::uint16_t>(1 << i);
            forces |= static_cast<std::uint32_t>(level - 1) << (3 * i);
        }
        if (zones == 0)
        {
            return;
        }
        effect[0] = 0x21;
        effect[1] = static_cast<std::uint8_t>(zones);
        effect[2] = static_cast<std::uint8_t>(zones >> 8);
        for (std::int32_t i = 0; i < 4; i++)
        {
            effect[3 + i] = static_cast<std::uint8_t>(forces >> (8 * i));
        }
    }

    void DualSense::fireEffect(std::uint8_t* effect, const TriggerProfile& profile, bool firing, bool heldPastBreak)
    {
        if (profile.FireShape == FireMode::Off)
        {
            return;
        }
        const auto force = [](std::int32_t percent)
        {
            return static_cast<std::uint8_t>((percent * 255 + 50) / 100);
        };
        if (firing && profile.Recoil != 0 && profile.FireShape == FireMode::Vibration)
        {
            effect[0] = 0x06;
            effect[1] = 15;
            effect[2] = 63;
            effect[3] = force(profile.Recoil);
        }
        else if (firing && profile.Recoil != 0 && profile.FireShape == FireMode::Kick)
        {
            // The wall moves forward for the shot, then lets go.
            effect[0] = 0x01;
            const std::int32_t threshold = std::max(1, (profile.FirePoint * 255 + 99) / 100);
            effect[1] = profile.CrossBreak ? static_cast<std::uint8_t>(std::max(0, threshold - 32)) : 0;
            effect[2] = force(profile.Recoil);
        }
        else if (profile.Fire != 0 && !(heldPastBreak && profile.FireShape == FireMode::Kick && profile.Recoil != 0 && profile.Duration != 0))
        {
            // The wall is felt on the pull; once it breaks, the motor rests between kicks.
            resistance(effect, profile.Fire, profile.FirePoint, AimMode::Constant);
        }
    }
}
