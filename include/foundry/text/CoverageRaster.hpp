#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/FontFace.hpp>

#include <cstdint>
#include <vector>

/// Font capture, outline reconstruction, glyph coverage and native text layout.
namespace foundry::text
{
    /// The area closed outlines cover in each texel of a grid.
    ///
    /// The area is exact for lines, and for curves flattened finely: each segment adds its
    /// signed area to the texels it crosses and to their right, which a sum along each row
    /// turns into coverage. Overlapping outlines of either winding count once. Coordinates are
    /// in texels, y down; what lies outside the grid is clipped. Reused across glyphs, to keep
    /// its storage.
    class FOUNDRY_API CoverageRaster
    {
    public:
        /// Empties the grid and sizes it.
        ///
        /// @param columns The grid's width in texels.
        /// @param rows The grid's height in texels.
        void Reset(std::uint32_t columns, std::uint32_t rows);

        /// Adds the area a straight segment of an outline encloses.
        ///
        /// @param from Where the segment starts, in texels.
        /// @param to Where it ends, in texels. A horizontal segment adds nothing.
        void Line(CurvePoint from, CurvePoint to);
        /// Adds the area a quadratic Bezier segment of an outline encloses, as lines enough that
        /// none strays from the curve by more than a small part of a texel.
        ///
        /// @param from Where the segment starts, in texels.
        /// @param control Its control point.
        /// @param to Where it ends.
        void Quadratic(CurvePoint from, CurvePoint control, CurvePoint to);

        /// Turns the areas added into each texel's coverage, 0 to 1, which Coverage() then
        /// reads.
        void Resolve();

        /// Reads one texel's coverage, once Resolve has run.
        ///
        /// @param x The texel's column, below the grid's width.
        /// @param y The texel's row, below the grid's height.
        /// @return Its coverage, 0 to 1.
        float Coverage(std::uint32_t x, std::uint32_t y) const noexcept
        {
            return cells[static_cast<std::size_t>(y) * stride + x];
        }

    private:
        std::uint32_t width = 0;  ///< The grid's width in texels.
        std::uint32_t height = 0; ///< The grid's height in texels.
        /// The texels in a row of cells: two more than the grid's width, for what a segment
        /// adds right of its last texel.
        std::uint32_t stride = 0;
        /// The areas added to each texel, rows of stride, each as a change from the texel
        /// before until Resolve turns them into coverage.
        std::vector<float> cells;
    };
}
