#pragma once

#include <foundry/Export.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Measures simulation time once per game frame, capping the step at the console's duration.
    ///
    /// @note BLACK advances its world a thirtieth of a second each frame, whatever the time the frame took: above
    ///       the console's 30 frames a second, the game ran fast. The clock now gives each step the time its
    ///       frame took, at most the thirtieth, so that the game keeps its speed at any frame rate and slows down
    ///       below 30 as it did on the console. The game's code that counts in steps rather than seconds is fixed
    ///       beside it, scaled by GetShare().
    class FOUNDRY_API FrameClock
    {
    public:
        /// Verifies the update, retail step and return sites before hooking either end of a timer update.
        ///
        /// @param hooks Group retaining the paired instruction hooks.
        /// @return False on any mismatch, leaving all timer instructions untouched.
        static bool Install(HookGroup& hooks);

        /// Shares the measured duration across timer updates for the same frame.
        ///
        /// @return Seconds since the last sample, capped at the retail step and initially equal to that step.
        static float GetSeconds();
        /// Reads the title's configured step duration.
        ///
        /// @return Seconds per console frame, normally one thirtieth.
        static float GetRetailSeconds();
        /// Measures this step relative to one console frame.
        ///
        /// @return A fraction from zero through one, or one for a nonpositive reference duration.
        static float GetShare();
        /// Rounds a countdown up to whole retail steps at higher frame rates.
        ///
        /// @param wait Countdown in seconds.
        /// @param rest Residual seconds applied after rounding.
        /// @return The duration of one to 4096 retail steps plus @p rest, or the unchanged wait without a world,
        ///         a positive reference or a faster update rate.
        static float WholeFrames(float wait, float rest);
    };

    /// Counts what the game does once a step at the console's rate, at a share of it each step.
    class FrameCounter
    {
    public:
        /// Adds the current frame's fraction and retains any excess.
        ///
        /// @return True once for each whole console step reached.
        bool Advance()
        {
            return Advance(FrameClock::GetShare());
        }

        /// Accumulates a subdivision of a title step.
        ///
        /// @param fraction Elapsed share of one interval, limited to one even after a stall.
        /// @return True when this update crosses a step boundary.
        bool Advance(double fraction) noexcept
        {
            if (!(fraction > 0.))
                return false;
            phase += fraction < 1. ? fraction : 1.;
            if (phase < 1.)
            {
                return false;
            }
            phase -= 1.;
            return true;
        }

        /// Fraction of the next simulation interval already consumed.
        ///
        /// @return Blend weight of the most recent completed pose.
        float GetProgress() const noexcept
        {
            return static_cast<float>(phase);
        }

    private:
        double phase = 0.; ///< Accumulated fraction toward the next console step.
    };
}
