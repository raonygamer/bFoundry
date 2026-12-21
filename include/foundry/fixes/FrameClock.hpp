#pragma once

#include <foundry/Export.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Measures simulation time once per game frame. Long frames can consume several retail
    /// intervals in one update. A stall beyond six intervals cannot advance the world further.
    class FOUNDRY_API FrameClock
    {
    public:
        static constexpr unsigned MaximumSteps = 6; ///< Largest advance per update, normally 200 ms.

        /// @param seconds Measured or requested duration in seconds.
        /// @param retail Seconds per console step.
        /// @return Time to simulate in this update, discarding excess time after a stall.
        static constexpr float LimitSeconds(float seconds, float retail) noexcept
        {
            return std::min(seconds, MaximumSteps * retail);
        }

        /// Verifies the update, retail step and return sites before hooking either end of a timer update.
        ///
        /// @param hooks Group retaining the paired instruction hooks.
        /// @return False on any mismatch, leaving all timer instructions untouched.
        static bool Install(HookGroup& hooks);

        /// Shares the measured duration across timer updates for the same frame.
        ///
        /// @return Seconds since the last sample, initially one retail step, bounded by MaximumSteps.
        static float GetSeconds();
        /// Replaces the measured duration, so that a test plays the same frames on every run.
        ///
        /// @param seconds Duration of each frame after the current one, bounded by MaximumSteps. Zero holds the
        ///                game still, none measures again.
        static void SetStep(std::optional<float> seconds);
        /// Reads the title's configured step duration.
        ///
        /// @return Seconds per console frame, normally one thirtieth.
        static float GetRetailSeconds();
        /// Measures this step relative to one console frame.
        ///
        /// @return Elapsed console steps, including the fractional part, or one for a nonpositive reference duration.
        static float GetShare();
        /// Rounds a countdown up to whole retail steps at higher frame rates.
        ///
        /// @param wait Countdown in seconds.
        /// @param rest Residual seconds applied after rounding.
        /// @return The duration of one to 4096 retail steps plus @p rest, or the unchanged wait without a world,
        ///         a positive reference or a faster update rate.
        static float WholeFrames(float wait, float rest);
    };

    /// Counts whole console intervals with fractional carry across changes in frame rate.
    class FrameCounter
    {
    public:
        /// @param share Duration in console steps, bounded by FrameClock::MaximumSteps.
        /// @return Whole ticks due for this update.
        constexpr std::uint8_t Advance(float share = FrameClock::GetShare()) noexcept
        {
            phase += share;
            const auto ticks = static_cast<std::uint8_t>(phase);
            phase -= ticks;
            return ticks;
        }

        /// @param remaining Current countdown value.
        /// @param ticks Console intervals consumed by this update.
        /// @return Remaining ticks, stopping at zero even when the interval spans expiration.
        static constexpr std::uint32_t Remaining(std::uint32_t remaining, std::uint32_t ticks) noexcept
        {
            return remaining - std::min(remaining, ticks);
        }

    private:
        /// Carry the fractional ticks in double precision. A one-time allowance of a third of a
        /// microsecond absorbs rounding in the retail interval (eight 125 ms shares sum to 29.999998).
        double phase = 0.00001;
    };
}
