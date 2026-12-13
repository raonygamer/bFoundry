#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace runner
{
    class Input;
}

namespace foundry::input
{
    // The DualSense's trigger motors, as the weapon in hand sets them: its walls, and a kick
    // or a vibration on each shot. Sends the controller its effects as they change.
    class FOUNDRY_API TriggerMotor
    {
    public:
        // dualSense is the DualSense in use, or 0; effects whether they play. sequence counts
        // the shots, each pulsing for duration milliseconds. Fills in the gauges' resistance.
        void Update(runner::Input& input, std::uint32_t dualSense, bool effects, std::string_view layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, TriggerGauges& gauges);

        // Lets the triggers go.
        void Release(runner::Input& input);

        // The device whose trigger feedback follows the effects sent, or 0.
        std::uint32_t GetFeedbackDevice() const noexcept
        {
            return feedbackDevice;
        }

    private:
        // The DualSense's effects report: its flags, then the right trigger's effect at 10
        // and the left's at 21.
        using Report = std::array<std::uint8_t, 47>;
        static constexpr std::size_t RightTrigger = 10;
        static constexpr std::size_t LeftTrigger = 21;

        static Report GetNeutral();
        void Describe(TriggerGauges& gauges) const;

        Report previous = {};
        std::uint32_t device = 0;
        std::uint32_t feedbackDevice = 0;
        std::uint64_t retryAfter = 0;
        std::uint64_t kickUntil = 0;
        std::uint64_t recoverUntil = 0;
        std::uint64_t delivered = 0;
    };
}
