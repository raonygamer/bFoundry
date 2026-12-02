#include "TriggerMotor.hpp"
#include "DualSense.hpp"

namespace input
{
    TriggerMotor::Report TriggerMotor::neutral()
    {
        Report report{};
        report[0] = 0x0c;
        report[10] = report[21] = 0x05;
        return report;
    }

    void TriggerMotor::release(const blackout::GamepadOutput& output)
    {
        if (m_Device)
            output.send(m_Device, neutral());
        *this = {};
    }

    void TriggerMotor::describe(blackout::TriggerGauges& gauges) const
    {
        for (int i = 0; i < 2; ++i)
        {
            const auto* effect = m_Previous.data() + (i ? 10 : 21);
            auto& gauge = gauges[i];
            gauge.Kickback = effect[0] == 0x01 || effect[0] == 0x06;
            const unsigned zones = effect[1] | unsigned(effect[2]) << 8;
            const std::uint32_t levels = effect[3] | std::uint32_t(effect[4]) << 8 | std::uint32_t(effect[5]) << 16 | std::uint32_t(effect[6]) << 24;
            for (int z = 0; z < 10; ++z)
                if (gauge.Kickback)
                    gauge.Resistance[z] = effect[effect[0] == 0x01 ? 2 : 3] / 255.f;
                else if (effect[0] == 0x21 && (zones & (1 << z)))
                    gauge.Resistance[z] = (1 + ((levels >> (3 * z)) & 7)) / 8.f;
        }
    }

    void TriggerMotor::update(const blackout::GamepadOutput& output, std::uint32_t device, bool effects, const char* layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, blackout::TriggerGauges& gauges)
    {
        if (m_Device != device)
        {
            release(output);
            m_Device = device;
            m_Delivered = sequence;
        }
        if (!device)
            return;
        if (!effects)
            m_FeedbackDevice = 0;
        auto report = neutral();
        bool releaseFirst = false, start = false, active = false, releasing = false;
        if (effects)
        {
            char aim = layout[15], fire = layout[7];
            if (aim == '6' || aim == '7')
                DualSense::resistance(report.data() + (aim == '7' ? 10 : 21), profile.Aim, profile.AimPoint, profile.AimShape);
            if (fire == '6' || fire == '7')
            {
                int offset = fire == '7' ? 10 : 21;
                bool pending = sequence != m_Delivered && duration && profile.Duration && profile.Recoil;
                releaseFirst = pending && profile.FireShape == FireMode::Kick && (m_Previous[offset] == 0x01 || now < m_RecoverUntil);
                start = pending && !releaseFirst;
                const auto& trigger = gauges[fire - '6'];
                const bool kick = duration && !releaseFirst && (start || now < m_KickUntil);
                const bool reachedRelease = profile.CrossBreak && profile.FireShape == FireMode::Kick && !trigger.Pressed;
                DualSense::fireEffect(report.data() + offset, profile, kick && !reachedRelease, trigger.Pressed);
                // Start with the authored impulse. If measured travel is still past the
                // break halfway through the pulse, use the remaining motor headroom.
                if (report[offset] == 0x01 && profile.CrossBreak && !start && m_KickUntil - now <= duration / 2)
                    report[offset + 2] = 255;
                active = report[offset] == 0x01 || report[offset] == 0x06;
                releasing = m_Previous[offset] == 0x01 && !active;
            }
        }
        if ((report != m_Previous || (sequence != m_Delivered && !releaseFirst)) && now >= m_RetryAfter)
        {
            if (output.send(device, report))
            {
                if (!releaseFirst)
                    m_Delivered = sequence;
                if (start && active)
                    m_KickUntil = now + duration;
                else if (!active)
                    m_KickUntil = 0;
                if (releasing)
                    m_RecoverUntil = now + 20;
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
            describe(gauges);
    }
}
