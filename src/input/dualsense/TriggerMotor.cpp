#include <foundry/input/dualsense/TriggerMotor.hpp>

#include <foundry/input/dualsense/DualSense.hpp>

#include <foundry/host/Input.hpp>

namespace foundry::input
{
    TriggerMotor::Report TriggerMotor::GetNeutral()
    {
        Report report = {};
        // The right and left triggers' effects are set: both off.
        report[0] = 0x0C;
        report[RightTrigger] = 0x05;
        report[LeftTrigger] = 0x05;
        return report;
    }

    void TriggerMotor::Release(foundry::host::Input& input)
    {
        if (device != 0)
        {
            static_cast<void>(input.SendControllerEffect(device, GetNeutral()));
        }
        *this = {};
    }

    void TriggerMotor::Describe(TriggerGauges& gauges) const
    {
        for (std::size_t i = 0; i < 2; i++)
        {
            const std::uint8_t* effect = previous.data() + (i != 0 ? RightTrigger : LeftTrigger);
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

    void TriggerMotor::Update(foundry::host::Input& input, std::uint32_t dualSense, bool effects, std::string_view layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, TriggerGauges& gauges)
    {
        if (device != dualSense)
        {
            Release(input);
            device = dualSense;
            delivered = sequence;
        }
        if (dualSense == 0)
        {
            return;
        }
        if (!effects)
        {
            feedbackDevice = 0;
        }
        Report report = GetNeutral();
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
                DualSense::Resistance(report.data() + (aim == '7' ? RightTrigger : LeftTrigger), profile.Aim, profile.AimPoint, profile.AimShape);
            }
            if (fire == '6' || fire == '7')
            {
                const std::size_t offset = fire == '7' ? RightTrigger : LeftTrigger;
                const bool pending = sequence != delivered && duration != 0 && profile.Duration != 0 && profile.Recoil != 0;
                releaseFirst = pending && profile.FireShape == FireMode::Kick && (previous[offset] == 0x01 || now < recoverUntil);
                start = pending && !releaseFirst;
                const TriggerGauge& trigger = gauges[fire - '6'];
                const bool kick = duration != 0 && !releaseFirst && (start || now < kickUntil);
                const bool reachedRelease = profile.CrossBreak && profile.FireShape == FireMode::Kick && !trigger.Pressed;
                DualSense::FireEffect(report.data() + offset, profile, kick && !reachedRelease, trigger.Pressed);
                // The kick starts at its set strength; still past the break halfway through
                // the pulse, it takes the motor's full force.
                if (report[offset] == 0x01 && profile.CrossBreak && !start && kickUntil - now <= duration / 2)
                {
                    report[offset + 2] = 255;
                }
                active = report[offset] == 0x01 || report[offset] == 0x06;
                releasing = previous[offset] == 0x01 && !active;
            }
        }
        if ((report != previous || (sequence != delivered && !releaseFirst)) && now >= retryAfter)
        {
            if (input.SendControllerEffect(dualSense, report))
            {
                if (!releaseFirst)
                {
                    delivered = sequence;
                }
                if (start && active)
                {
                    kickUntil = now + duration;
                }
                else if (!active)
                {
                    kickUntil = 0;
                }
                if (releasing)
                {
                    recoverUntil = now + 20;
                }
                previous = report;
                feedbackDevice = effects ? dualSense : 0;
            }
            else
            {
                feedbackDevice = 0;
                retryAfter = now + 250;
            }
        }
        if (effects)
        {
            Describe(gauges);
        }
    }
}
