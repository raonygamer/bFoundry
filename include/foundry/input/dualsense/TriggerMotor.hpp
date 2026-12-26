#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/dualsense/TriggerProfile.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace foundry::host
{
    class Input;
}

namespace foundry::input
{
    /// The DualSense's trigger motors, as the weapon in hand sets them: its walls, and a kick or a vibration on
    /// each shot. Sends the controller its effects as they change.
    class FOUNDRY_API TriggerMotor
    {
    public:
        /// Sends changed effects and fresh pulses, releasing the previous device on a switch. A failed send
        /// postpones retries.
        ///
        /// @param input Host controller output.
        /// @param dualSense DualSense connection ID or zero without one.
        /// @param effects Whether motor effects are currently allowed.
        /// @param layout Sixteen physical bindings in action order.
        /// @param profile Current controller settings.
        /// @param sequence Monotonic count of simulated events.
        /// @param duration Requested pulse length in milliseconds.
        /// @param now Monotonic time in milliseconds.
        /// @param gauges Current pull states updated with delivered resistance.
        void Update(foundry::host::Input& input, std::uint32_t dualSense, bool effects, std::string_view layout, const TriggerProfile& profile, std::uint64_t sequence, std::uint32_t duration, std::uint64_t now, TriggerGauges& gauges);

        /// Requests neutral triggers and forgets the previous device and pulse.
        ///
        /// @param input Host controller output.
        void Release(foundry::host::Input& input);

        /// Checks for usable feedback after a report.
        ///
        /// @return Device ID or zero without an accepted active effect report.
        std::uint32_t GetFeedbackDevice() const noexcept
        {
            return feedbackDevice;
        }

    private:
        /// The DualSense's effects report: its flags, then the right trigger's effect at 10 and the left's at 21.
        using Report = std::array<std::uint8_t, 47>;
        static constexpr std::size_t RightTrigger = 10; ///< Byte offset of the right effect in the output report.
        static constexpr std::size_t LeftTrigger = 21;  ///< Byte offset of the left effect in the output report.

        /// Builds a report that releases both triggers.
        ///
        /// @return Output bytes with both effect modes set to neutral.
        static Report GetNeutral();
        /// Decodes the last accepted output for the HUD.
        ///
        /// @param gauges Physical gauges receiving pulse and resistance data.
        void Describe(TriggerGauges& gauges) const;

        Report previous = {};             ///< Last accepted report for change detection.
        std::uint32_t device = 0;         ///< Connection owning the current motor state.
        std::uint32_t feedbackDevice = 0; ///< Connection whose resistance feedback is usable.
        std::uint64_t retryAfter = 0;     ///< Earliest retry time in monotonic milliseconds.
        std::uint64_t kickUntil = 0;      ///< End of the current feedback pulse in milliseconds.
        std::uint64_t recoverUntil = 0;   ///< Earliest time for a new kick after release.
        std::uint64_t delivered = 0;      ///< Sequence already consumed for the current device.
    };
}
