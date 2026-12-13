#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace foundry::ui::animation
{
    // One axis of a corner marker's sweep as a menu opens: where its authored path runs
    // between the extremes of the authored list, placed instead between those of the list
    // shown.
    class MenuSweepAxis
    {
    public:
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

        // Where the marker goes at frame, authored at position, for a list from targetLow
        // to targetHigh, the marker's ink from inkLow to inkHigh about its pivot.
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
        float low = 0.f, high = 0.f, last = 0.f, end = 0.f, anchor = 0.f;
        std::size_t turn = 0;
    };
}
