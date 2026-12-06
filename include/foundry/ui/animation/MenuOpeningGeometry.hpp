#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/ui/animation/MenuFrame.hpp>
#include <foundry/ui/animation/MenuSweepAxis.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace foundry::ui::animation
{
    class SelectorLayout;

    // A menu's opening, as its page's timeline plays it: two corner markers that sweep
    // around the authored list, and a flash over each row. Both are moved to the rows the
    // page shows, the markers around their extent and the flashes onto them.
    class FOUNDRY_API MenuOpeningGeometry
    {
    public:
        // Places the markers in holder, the clip of the page's rows, around rows: rows width
        // times the selector's row wide, and, in stageSpace, placed in the stage's units, the
        // markers shown, rather than fitted to the selector laid out.
        void update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, float width = 1.f, bool stageSpace = false);
        // Places the flash clip over row.
        void alignFlash(const MenuFrame& frame, GPointer<apt::CIH> clip, GPointer<apt::CIH> row) const;

    private:
        struct Point
        {
            float X, Y;
        };

        // One marker: its authored path, frame by frame.
        struct FOUNDRY_API Track
        {
            std::int32_t Depth = -1;
            GPointer<const apt::Character> Character;
            apt::Bounds Extent = {};
            std::vector<Point> Positions;
            MenuSweepAxis Horizontal, Vertical;

            void fitEdges(float strokeWeight);
        };

        apt::Bounds rowBounds(GPointer<apt::CIH> row) const;

        std::uint32_t m_LastSearchFrame = UINT32_MAX;
        // The holder's axes, from the selector's space.
        std::array<float, 4> m_Axes = { 1.f, 0.f, 0.f, 1.f };
        // A row's extent as the selector's box covers it, and as placed in the holder.
        apt::Bounds m_Row = {};
        apt::Bounds m_Target = {};
        std::array<Track, 2> m_Tracks = {};
    };
}
