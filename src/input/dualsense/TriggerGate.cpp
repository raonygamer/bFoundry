#include <blackout/input/dualsense/TriggerGate.hpp>

#include <algorithm>

namespace blackout::input
{
    float TriggerGate::zoom(std::int32_t raw, std::int32_t weapon) const
    {
        if (raw == 255)
        {
            return 1.f;
        }
        if (raw <= m_AimOrigin)
        {
            return 0.f;
        }
        if (weapon == WA2000 && m_AimOrigin < 128)
        {
            return raw < 128 ? .5f * static_cast<float>(raw - m_AimOrigin) / static_cast<float>(128 - m_AimOrigin) : .5f + .5f * static_cast<float>(raw - 128) / 127.f;
        }
        return static_cast<float>(raw - m_AimOrigin) / static_cast<float>(255 - m_AimOrigin);
    }

    AimPressure TriggerGate::filter(const GamepadSample& sample, std::int32_t weapon, const TriggerProfile& profile, std::uint32_t feedback, std::uint8_t& left, std::uint8_t& right, TriggerGauges& gauges)
    {
        if (weapon != m_Weapon || !sample.Connected || !sample.Gameplay)
        {
            *this = {};
            m_Weapon = weapon;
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
            if (source != m_Sources[action])
            {
                m_Pressed[action] = false;
            }
            m_Sources[action] = source;
            if (!sample.Connected || (source != '6' && source != '7'))
            {
                continue;
            }
            const std::int32_t axis = source - '6';
            std::uint8_t& value = axis != 0 ? right : left;
            const std::int32_t raw = value;
            bool down = raw != 0;
            float pressure = raw / 255.f;
            if (weapon >= 0 && static_cast<std::size_t>(weapon) < WeaponCount)
            {
                const std::int32_t point = action != 0 ? profile.FirePoint : profile.AimPoint;
                const std::int32_t threshold = std::max(1, (point * 255 + 99) / 100);
                const std::uint32_t bit = 1u << axis;
                const bool load = profile.FollowResistance && (feedback & bit) != 0 &&
                                  (action != 0 ? profile.Fire != 0 && profile.FireShape != FireMode::Off : profile.Aim != 0 && profile.AimShape != AimMode::Off);
                down = m_Pressed[action] ? raw >= std::max(1, threshold - 5) : raw >= threshold && (!load || (feedback & (bit << 2)) != 0);
                if (action == 0 && down)
                {
                    // A load reported late zooms from where the wall actually broke.
                    if (!m_Pressed[action])
                    {
                        m_AimOrigin = load ? raw : threshold;
                    }
                    pressure = zoom(raw, weapon);
                }
                gauges[axis].Actuation = (action == 0 && down ? m_AimOrigin : threshold) / 255.f;
                gauges[axis].Pressed = down;
                value = down ? 255 : 0;
            }
            m_Pressed[action] = down;
            if (action == 0)
            {
                aim = { down ? pressure : 0.f, down };
            }
        }
        return aim;
    }
}
