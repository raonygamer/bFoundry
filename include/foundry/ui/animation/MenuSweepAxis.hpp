#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace foundry::ui::animation
{
    /// Maps one coordinate of a corner marker's path onto the displayed list.
    class MenuSweepAxis
    {
    public:
        /// Finds the final turn and corrects for an inset pivot on the last leg.
        ///
        /// @note BLACK's options markers trace two sides at full scale before approaching their final corners.
        /// @tparam Point Sample type with a floating-point coordinate.
        /// @param positions Nonempty path ordered by movie frame.
        /// @param coordinate Member along this axis.
        /// @param authoredLow Smallest authored coordinate.
        /// @param authoredHigh Largest authored coordinate, greater than the smallest.
        template <typename Point>
        void Measure(std::span<const Point> positions, float Point::* coordinate, float authoredLow, float authoredHigh)
        {
            low = authoredLow;
            high = authoredHigh;
            last = positions.back().*coordinate;
            end = last - authoredLow <= authoredHigh - last ? 0.f : 1.f;
            // The options page traces two sides of the box before it nears its last corner.
            // The earlier legs use the whole authored range; only the leg after the opposite
            // extreme is corrected for the inset pivot it ends on.
            const float opposite = end == 0.f ? authoredHigh : authoredLow;
            turn = 0;
            for (std::size_t index = 0; index < positions.size(); ++index)
            {
                if (positions[index].*coordinate == opposite)
                {
                    turn = index;
                }
            }
            anchor = positions[turn].*coordinate;
        }

        /// Aligns the inward tip with the list edge at each extreme.
        ///
        /// @param frame Zero-based movie frame.
        /// @param position Authored pivot at this frame.
        /// @param targetLow Near edge of the displayed list.
        /// @param targetHigh Far edge of the displayed list.
        /// @param inkLow Lower ink extent relative to the marker pivot.
        /// @param inkHigh Upper ink extent relative to the marker pivot.
        /// @return Pivot coordinate clamped to the measured sweep.
        float Place(std::size_t frame, float position, float targetLow, float targetHigh, float inkLow, float inkHigh) const
        {
            float progress = (position - low) / (high - low);
            if (frame > turn && last != anchor)
            {
                const float start = (anchor - low) / (high - low);
                progress = std::lerp(start, end, (position - anchor) / (last - anchor));
            }
            // At either extreme, the tip facing in touches the list's edge.
            return std::lerp(targetLow - inkHigh, targetHigh - inkLow, std::clamp(progress, 0.f, 1.f));
        }

    private:
        float low = 0.f,      ///< Smallest authored coordinate.
            high = 0.f,       ///< Largest authored coordinate.
            last = 0.f,       ///< Final authored pivot.
            end = 0.f,        ///< Normalized destination edge, zero or one.
            anchor = 0.f;     ///< Pivot at the last turn.
        std::size_t turn = 0; ///< Last sample at the opposite extreme, or the start if never reached.
    };
}
