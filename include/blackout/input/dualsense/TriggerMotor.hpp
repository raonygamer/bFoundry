#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/dualsense/TriggerProfile.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace brunner
{
    class Input;
}

namespace blackout::input
{
    // The DualSense's trigger motors, as the weapon in hand sets them: its walls, and a kick
    // or a vibration on each shot. Sends the controller its effects as they change.
    class BLACKOUT_API TriggerMotor
    {
    public:
        // device is the DualSense in use, or 0; effects whether they play. sequence counts
        // the shots, each pulsing for duration milliseconds. Fills in the gauges' resistance.
        void update(brunner::Input& input, std::uint32_t device, bool effects, std::string_view layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, TriggerGauges& gauges);

        // Lets the triggers go.
        void release(brunner::Input& input);

        // The device whose trigger feedback follows the effects sent, or 0.
        std::uint32_t feedbackDevice() const noexcept
        {
            return m_FeedbackDevice;
        }

    private:
        // The DualSense's effects report: its flags, then the right trigger's effect at 10
        // and the left's at 21.
        using Report = std::array<std::uint8_t, 47>;
        static constexpr std::size_t RightTrigger = 10;
        static constexpr std::size_t LeftTrigger = 21;

        static Report neutral();
        void describe(TriggerGauges& gauges) const;

        Report m_Previous = {};
        std::uint32_t m_Device = 0;
        std::uint32_t m_FeedbackDevice = 0;
        std::uint64_t m_RetryAfter = 0;
        std::uint64_t m_KickUntil = 0;
        std::uint64_t m_RecoverUntil = 0;
        std::uint64_t m_Delivered = 0;
    };
}
