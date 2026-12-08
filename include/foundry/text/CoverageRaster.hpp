#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/FontFace.hpp>

#include <cstdint>
#include <vector>

namespace foundry::text
{
    // The area closed outlines cover in each texel of a grid, exactly for lines and for
    // curves flattened finely: each segment adds its signed area to the texels it crosses
    // and to their right, which a sum along each row turns into coverage. Overlapping
    // outlines of either winding count once. Coordinates are in texels, y down; what lies
    // outside the grid is clipped. Reused across glyphs, to keep its storage.
    class FOUNDRY_API CoverageRaster
    {
    public:
        // Empties the grid, width by height texels.
        void reset(std::uint32_t width, std::uint32_t height);

        void line(CurvePoint from, CurvePoint to);
        void quadratic(CurvePoint from, CurvePoint control, CurvePoint to);

        // Turns the areas added into each texel's coverage, 0 to 1, which coverage() then
        // reads.
        void resolve();

        float coverage(std::uint32_t x, std::uint32_t y) const noexcept
        {
            return m_Cells[static_cast<std::size_t>(y) * m_Stride + x];
        }

    private:
        std::uint32_t m_Width = 0;
        std::uint32_t m_Height = 0;
        // Two texels wider than the grid, for what a segment adds right of its last.
        std::uint32_t m_Stride = 0;
        std::vector<float> m_Cells;
    };
}
