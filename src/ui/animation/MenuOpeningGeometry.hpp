#pragma once
#include "DisplayClip.hpp"
#include "MenuSweepAxis.hpp"
#include <array>
#include <blackout/MenuFrame.hpp>
#include <span>
#include <vector>

namespace ui
{
    using namespace blackout::movie;
    using MenuBounds = blackout::ClipBounds;

    class MenuOpeningGeometry
    {
    public:
        void update(const blackout::MenuFrame& frameAPI, ClipHandle holder, std::span<const ClipHandle> rows, float widthScale, bool showSweep);
        void alignFlash(const blackout::MenuFrame& frameAPI, ClipHandle clip, ClipHandle row) const;

    private:
        struct Point
        {
            float X, Y;
        };

        struct Track
        {
            int Depth = -1;
            uint32_t Character = 0;
            MenuBounds Extent{};
            std::vector<Point> Positions;
            MenuSweepAxis Horizontal, Vertical;
            void fitEdges(float strokeWeight);
        };

        uint32_t m_LastSearchFrame = UINT32_MAX;
        MenuBounds rowBounds(ClipHandle row) const;
        std::array<float, 4> m_Axes{ 1, 0, 0, 1 };
        MenuBounds m_Row{}, m_Target{};
        std::array<Track, 2> m_Tracks{};
    };
}
