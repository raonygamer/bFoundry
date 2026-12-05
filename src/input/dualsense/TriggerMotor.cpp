#include <blackout/input/dualsense/TriggerMotor.hpp>

#include <blackout/input/dualsense/DualSense.hpp>

#include <brunner/Input.hpp>

namespace blackout::input
{
    TriggerMotor::Report TriggerMotor::neutral()
    {
        Report report = {};
        // The right and left triggers' effects are set: both off.
        report[0] = 0x0C;
        report[RightTrigger] = 0x05;
        report[LeftTrigger] = 0x05;
        return report;
    }

    void TriggerMotor::release(brunner::Input& input)
    {
        if (m_Device != 0)
        {
            static_cast<void>(input.sendControllerEffect(m_Device, neutral()));
        }
        *this = {};
    }

    void TriggerMotor::describe(TriggerGauges& gauges) const
    {
        for (std::size_t i = 0; i < 2; i++)
        {
            const std::uint8_t* effect = m_Previous.data() + (i != 0 ? RightTrigger : LeftTrigger);
            TriggerGauge& gauge = gauges[i];
            gauge.Kickback = effect[0] == 0x01 || effect[0] == 0x06;
            const std::uint32_t zones = effect[1] | std::uint32_t(effect[2]) << 8;
            const std::uint32_t levels = effect[3] | std::uint32_t(effect[4]) << 8 | std::uint32_t(effect[5]) << 16 | std::uint32_t(effect[6]) << 24;
            for (std::size_t zone = 0; zone < gauge.Resistance.size(); zone++)
            {
                if (gauge.Kickback)
                {
                    gauge.Resistance[zone] = effect[effect[0] == 0x01 ? 2 : 3] / 255.f;
                }
                else if (effect[0] == 0x21 && (zones & 1u << zone) != 0)
                {
                    gauge.Resistance[zone] = static_cast<float>(1 + (levels >> (3 * zone) & 7)) / 8.f;
                }
            }
        }
    }

    void TriggerMotor::update(brunner::Input& input, std::uint32_t device, bool effects, std::string_view layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, TriggerGauges& gauges)
    {
        if (m_Device != device)
        {
            release(input);
            m_Device = device;
            m_Delivered = sequence;
        }
        if (device == 0)
        {
            return;
        }
        if (!effects)
        {
            m_FeedbackDevice = 0;
        }
        Report report = neutral();
        bool releaseFirst = false;
        bool start = false;
        bool active = false;
        bool releasing = false;
        if (effects && layout.size() == 16)
        {
            const char aim = layout[15];
            const char fire = layout[7];
            if (aim == '6' || aim == '7')
            {
                DualSense::resistance(report.data() + (aim == '7' ? RightTrigger : LeftTrigger), profile.Aim, profile.AimPoint, profile.AimShape);
            }
            if (fire == '6' || fire == '7')
            {
                const std::size_t offset = fire == '7' ? RightTrigger : LeftTrigger;
                const bool pending = sequence != m_Delivered && duration != 0 && profile.Duration != 0 && profile.Recoil != 0;
                releaseFirst = pending && profile.FireShape == FireMode::Kick && (m_Previous[offset] == 0x01 || now < m_RecoverUntil);
                start = pending && !releaseFirst;
                const TriggerGauge& trigger = gauges[fire - '6'];
                const bool kick = duration != 0 && !releaseFirst && (start || now < m_KickUntil);
                const bool reachedRelease = profile.CrossBreak && profile.FireShape == FireMode::Kick && !trigger.Pressed;
                DualSense::fireEffect(report.data() + offset, profile, kick && !reachedRelease, trigger.Pressed);
                // The kick starts at its set strength; still past the break halfway through
                // the pulse, it takes the motor's full force.
                if (report[offset] == 0x01 && profile.CrossBreak && !start && m_KickUntil - now <= duration / 2)
                {
                    report[offset + 2] = 255;
                }
                active = report[offset] == 0x01 || report[offset] == 0x06;
                releasing = m_Previous[offset] == 0x01 && !active;
            }
        }
        if ((report != m_Previous || (sequence != m_Delivered && !releaseFirst)) && now >= m_RetryAfter)
        {
            if (input.sendControllerEffect(device, report))
            {
                if (!releaseFirst)
                {
                    m_Delivered = sequence;
                }
                if (start && active)
                {
                    m_KickUntil = now + duration;
                }
                else if (!active)
                {
                    m_KickUntil = 0;
                }
                if (releasing)
                {
                    m_RecoverUntil = now + 20;
                }
                m_Previous = report;
                m_FeedbackDevice = effects ? device : 0;
            }
            else
            {
                m_FeedbackDevice = 0;
                m_RetryAfter = now + 250;
            }
        }
        if (effects)
        {
            describe(gauges);
        }
    }
}
