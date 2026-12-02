#pragma once
#include <algorithm>
#include <blackout/NativeStage.hpp>

namespace blackout
{
    // Arrange native controls in stage space after their animated parents have moved.
    class StageLayout
    {
    public:
        StageLayout(const NativeStage& stage, std::uint32_t anchor, bool leaving, std::uint32_t focused, std::uint32_t selector) :
            m_Stage(stage),
            m_Anchor(anchor),
            m_Leaving(leaving),
            m_Focused(focused),
            m_Selector(selector)
        {
        }

        void place(std::uint32_t clip, float x, float y, float scale = 1.f) const
        {
            if (!clip)
                return;
            m_Stage.copyColour(clip, m_Anchor, m_Leaving);
            m_Stage.place(clip, x, y, scale);
            if (m_Selector && clip == m_Focused)
                m_Stage.place(m_Selector, x, y, scale);
        }

        void cover(std::uint32_t clip, const float* bounds, float width, float height, float centreX, float centreY) const
        {
            if (!clip || bounds[2] <= bounds[0] || bounds[3] <= bounds[1])
                return;
            float scale = std::max(width / (bounds[2] - bounds[0]), height / (bounds[3] - bounds[1]));
            m_Stage.place(clip, centreX - scale * (bounds[0] + bounds[2]) * .5f, centreY - scale * (bounds[1] + bounds[3]) * .5f, scale);
        }

    private:
        const NativeStage& m_Stage;
        std::uint32_t m_Anchor;
        bool m_Leaving;
        std::uint32_t m_Focused, m_Selector;
    };
}
