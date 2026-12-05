#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace blackout::ui::animation
{
    // One axis of a corner marker's sweep as a menu opens: where its authored path runs
    // between the extremes of the authored list, placed instead between those of the list
    // shown.
    class MenuSweepAxis
    {
    public:
        template <typename Point>
        void measure(std::span<const Point> positions, float Point::* coordinate, float low, float high)
        {
            m_Low = low;
            m_High = high;
            m_Last = positions.back().*coordinate;
            m_End = m_Last - low <= high - m_Last ? 0.f : 1.f;
            // The options page traces two sides of the box before it nears its last corner.
            // The earlier legs use the whole authored range; only the leg after the opposite
            // extreme is corrected for the inset pivot it ends on.
            const float opposite = m_End == 0.f ? high : low;
            m_Turn = 0;
            for (std::size_t index = 0; index < positions.size(); ++index)
            {
                if (positions[index].*coordinate == opposite)
                {
                    m_Turn = index;
                }
            }
            m_Anchor = positions[m_Turn].*coordinate;
        }

        // Where the marker goes at frame, authored at position, for a list from targetLow
        // to targetHigh, the marker's ink from inkLow to inkHigh about its pivot.
        float place(std::size_t frame, float position, float targetLow, float targetHigh, float inkLow, float inkHigh) const
        {
            float progress = (position - m_Low) / (m_High - m_Low);
            if (frame > m_Turn && m_Last != m_Anchor)
            {
                const float start = (m_Anchor - m_Low) / (m_High - m_Low);
                progress = std::lerp(start, m_End, (position - m_Anchor) / (m_Last - m_Anchor));
            }
            // At either extreme, the tip facing in touches the list's edge.
            return std::lerp(targetLow - inkHigh, targetHigh - inkLow, std::clamp(progress, 0.f, 1.f));
        }

    private:
        float m_Low = 0.f, m_High = 0.f, m_Last = 0.f, m_End = 0.f, m_Anchor = 0.f;
        std::size_t m_Turn = 0;
    };
}
