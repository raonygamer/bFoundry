#include <foundry/input/dualsense/TriggerGate.hpp>

#include <algorithm>

namespace foundry::input
{
    float TriggerGate::Zoom(std::int32_t raw, std::int32_t weaponID) const
    {
        if (raw == 255)
        {
            return 1.f;
        }
        if (raw <= aimOrigin)
        {
            return 0.f;
        }
        if (weaponID == WA2000 && aimOrigin < 128)
        {
            return raw < 128 ? .5f * static_cast<float>(raw - aimOrigin) / static_cast<float>(128 - aimOrigin) : .5f + .5f * static_cast<float>(raw - 128) / 127.f;
        }
        return static_cast<float>(raw - aimOrigin) / static_cast<float>(255 - aimOrigin);
    }

    AimPressure TriggerGate::Filter(const GamepadSample& sample, std::int32_t weaponID, const TriggerProfile& profile, std::uint32_t feedback, std::uint8_t& left, std::uint8_t& right, TriggerGauges& gauges)
    {
        if (weaponID != weapon || !sample.Connected || !sample.Gameplay)
        {
            *this = {};
            weapon = weaponID;
        }
        gauges = {};
        gauges[0].Travel = left / 255.f;
        gauges[1].Travel = right / 255.f;
        AimPressure aim;
        for (std::int32_t action = 0; action < 2; action++)
        {
            // The game aims with the right stick's click and fires with the right trigger: a
            // trigger bound to either acts as set.
            const char source = sample.Bindings.size() == 16 ? sample.Bindings[action ? 7 : 15] : 0;
            if (source != sources[action])
            {
                pressed[action] = false;
            }
            sources[action] = source;
            if (!sample.Connected || (source != '6' && source != '7'))
            {
                continue;
            }
            const std::int32_t axis = source - '6';
            std::uint8_t& value = axis != 0 ? right : left;
            const std::int32_t raw = value;
            bool down = raw != 0;
            float pressure = raw / 255.f;
            if (weaponID >= 0 && static_cast<std::size_t>(weaponID) < WeaponCount)
            {
                const std::int32_t point = action != 0 ? profile.FirePoint : profile.AimPoint;
                const std::int32_t threshold = std::max(1, (point * 255 + 99) / 100);
                const std::uint32_t bit = 1u << axis;
                const bool load = profile.FollowResistance && (feedback & bit) != 0 &&
                                  (action != 0 ? profile.Fire != 0 && profile.FireShape != FireMode::Off : profile.Aim != 0 && profile.AimShape != AimMode::Off);
                down = pressed[action] ? raw >= std::max(1, threshold - 5) : raw >= threshold && (!load || (feedback & (bit << 2)) != 0);
                if (action == 0 && down)
                {
                    // A load reported late zooms from where the wall actually broke.
                    if (!pressed[action])
                    {
                        aimOrigin = load ? raw : threshold;
                    }
                    pressure = Zoom(raw, weaponID);
                }
                gauges[axis].Actuation = (action == 0 && down ? aimOrigin : threshold) / 255.f;
                gauges[axis].Pressed = down;
                value = down ? 255 : 0;
            }
            pressed[action] = down;
            if (action == 0)
            {
                aim = { down ? pressure : 0.f, down };
            }
        }
        return aim;
    }
}
