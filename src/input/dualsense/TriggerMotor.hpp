#pragma once
#include "TriggerProfile.hpp"
#include <blackout/GamepadEffects.hpp>

namespace input
{
    class TriggerMotor
    {
    public:
        void update(const blackout::GamepadOutput& output, std::uint32_t device, bool effects, const char* layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, blackout::TriggerGauges& gauges);
        void release(const blackout::GamepadOutput& output);

        std::uint32_t feedbackDevice() const
        {
            return m_FeedbackDevice;
        }

    private:
        using Report = std::array<std::uint8_t, 47>;
        Report m_Previous{};
        std::uint32_t m_Device{}, m_FeedbackDevice{};
        std::uint64_t m_RetryAfter{}, m_KickUntil{}, m_RecoverUntil{}, m_Delivered{};
        static Report neutral();
        void describe(blackout::TriggerGauges& gauges) const;
    };
}
