#include "TriggerGate.hpp"
#include <algorithm>

namespace input
{
    float TriggerGate::zoom(int raw, int weapon) const
    {
        if (raw == 255)
            return 1.f;
        if (raw <= m_AimOrigin)
            return 0.f;
        if (weapon == WA2000 && m_AimOrigin < 128)
            return raw < 128 ? .5f * (raw - m_AimOrigin) / (128 - m_AimOrigin) : .5f + .5f * (raw - 128) / 127;
        return float(raw - m_AimOrigin) / (255 - m_AimOrigin);
    }

    blackout::AimPressure TriggerGate::filter(const blackout::GamepadSample& sample, int weapon, const TriggerProfile& profile, unsigned feedback, std::uint8_t& left, std::uint8_t& right, blackout::TriggerGauges& gauges)
    {
        if (weapon != m_Weapon || !sample.Connected || !sample.Gameplay)
        {
            *this = {};
            m_Weapon = weapon;
        }
        gauges = {};
        gauges[0].Travel = left / 255.f;
        gauges[1].Travel = right / 255.f;
        blackout::AimPressure aim;
        for (int action = 0; action < 2; ++action)
        {
            char source = sample.Bindings[action ? 7 : 15];
            if (source != m_Sources[action])
                m_Pressed[action] = false;
            m_Sources[action] = source;
            if (!sample.Connected || (source != '6' && source != '7'))
                continue;
            const int axis = source - '6';
            auto& value = axis ? right : left;
            int raw = value;
            bool down = raw != 0;
            float pressure = raw / 255.f;
            if (static_cast<unsigned>(weapon) < WeaponCount)
            {
                int point = action ? profile.FirePoint : profile.AimPoint;
                int threshold = std::max(1, (point * 255 + 99) / 100);
                unsigned bit = 1u << axis;
                bool load = profile.FollowResistance && (feedback & bit) &&
                            (action ? (profile.Fire && profile.FireShape != FireMode::Off) : (profile.Aim && profile.AimShape != AimMode::Off));
                down = m_Pressed[action] ? raw >= std::max(1, threshold - 5) : raw >= threshold && (!load || (feedback & (bit << 2)));
                if (!action && down)
                {
                    // A delayed load report sets zero zoom at the actual break for this pull.
                    if (!m_Pressed[action])
                        m_AimOrigin = load ? raw : threshold;
                    pressure = zoom(raw, weapon);
                }
                gauges[axis].Actuation = (!action && down ? m_AimOrigin : threshold) / 255.f;
                gauges[axis].Pressed = down;
                value = down ? 255 : 0;
            }
            m_Pressed[action] = down;
            if (!action)
                aim = { down ? pressure : 0.f, down };
        }
        return aim;
    }
}
