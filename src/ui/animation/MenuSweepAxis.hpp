#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

namespace ui
{
    class MenuSweepAxis
    {
    public:
        template <class Point>
        void measure(std::span<const Point> positions, float Point::* coordinate, float low, float high)
        {
            m_Low = low;
            m_High = high;
            m_Last = positions.back().*coordinate;
            m_End = m_Last - low <= high - m_Last ? 0.f : 1.f;
            // Options traces two sides of the box before approaching its final corner.
            // Earlier legs use the whole authored range. Only the leg after the
            // opposite extreme needs correction for the endpoint's inset pivot.
            const float opposite = m_End == 0.f ? high : low;
            m_Turn = 0;
            for (std::size_t i = 0; i < positions.size(); ++i)
                if (positions[i].*coordinate == opposite)
                    m_Turn = i;
            m_Anchor = positions[m_Turn].*coordinate;
        }

        float place(std::size_t frame, float position, float targetLow, float targetHigh, float inkLow, float inkHigh) const
        {
            float progress = (position - m_Low) / (m_High - m_Low);
            if (frame > m_Turn && m_Last != m_Anchor)
            {
                const float start = (m_Anchor - m_Low) / (m_High - m_Low);
                progress = std::lerp(start, m_End, (position - m_Anchor) / (m_Last - m_Anchor));
            }
            // At either extreme the inward-facing tip touches the list perimeter.
            return std::lerp(targetLow - inkHigh, targetHigh - inkLow, std::clamp(progress, 0.f, 1.f));
        }

    private:
        float m_Low{}, m_High{}, m_Last{}, m_End{}, m_Anchor{};
        std::size_t m_Turn{};
    };
}
