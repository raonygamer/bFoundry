#include <foundry/text/CoverageRaster.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::text
{
    namespace
    {
        /// Adds signed segment coverage to a scanline as differences between neighboring texels.
        ///
        /// @param cells Row accumulator with two guard entries beyond its width.
        /// @param limit Right clipping boundary in texels.
        /// @param from Segment start X within this row.
        /// @param to Segment end X within this row.
        /// @param area Signed height contributing to all texels to the right and part of each crossed texel.
        void Accumulate(float* cells, float limit, float from, float to, float area)
        {
            const float x0 = std::clamp(std::min(from, to), 0.0f, limit);
            const float x1 = std::clamp(std::max(from, to), 0.0f, limit);
            const float x0Floor = std::floor(x0);
            const auto first = static_cast<std::uint32_t>(x0Floor);
            const float x1Ceil = std::ceil(x1);
            const auto last = static_cast<std::uint32_t>(x1Ceil);
            if (last <= first + 1)
            {
                // Within one texel: the part right of its middle.
                const float middle = 0.5f * (x0 + x1) - x0Floor;
                cells[first] += area - area * middle;
                cells[first + 1] += area * middle;
                return;
            }
            // Across several: the triangles at its ends, and a step of the same slope in
            // each texel between.
            const float step = 1.0f / (x1 - x0);
            const float firstPart = x0 - x0Floor;
            const float firstArea = 0.5f * step * (1.0f - firstPart) * (1.0f - firstPart);
            const float lastPart = x1 - x1Ceil + 1.0f;
            const float lastArea = 0.5f * step * lastPart * lastPart;
            cells[first] += area * firstArea;
            if (last == first + 2)
            {
                cells[first + 1] += area * (1.0f - firstArea - lastArea);
            }
            else
            {
                const float second = step * (1.5f - firstPart);
                cells[first + 1] += area * (second - firstArea);
                for (std::uint32_t x = first + 2; x < last - 1; ++x)
                {
                    cells[x] += area * step;
                }
                const float before = second + static_cast<float>(last - first - 3) * step;
                cells[last - 1] += area * (1.0f - before - lastArea);
            }
            cells[last] += area * lastArea;
        }
    }

    void CoverageRaster::Reset(std::uint32_t columns, std::uint32_t rows)
    {
        width = columns;
        height = rows;
        stride = columns + 2;
        cells.assign(static_cast<std::size_t>(stride) * rows, 0.0f);
    }

    void CoverageRaster::Line(CurvePoint from, CurvePoint to)
    {
        if (from.Y == to.Y)
        {
            return;
        }
        const float direction = from.Y < to.Y ? 1.0f : -1.0f;
        if (from.Y > to.Y)
        {
            std::swap(from, to);
        }
        const float slope = (to.X - from.X) / (to.Y - from.Y);
        const float top = std::max(from.Y, 0.0f);
        const float bottom = std::min(to.Y, static_cast<float>(height));
        if (top >= bottom)
        {
            return;
        }
        float x = from.X + (top - from.Y) * slope;
        const auto end = static_cast<std::uint32_t>(std::ceil(bottom));
        for (auto row = static_cast<std::uint32_t>(top); row < end; ++row)
        {
            const float covered = std::min(static_cast<float>(row + 1), bottom) - std::max(static_cast<float>(row), top);
            const float next = x + slope * covered;
            Accumulate(cells.data() + static_cast<std::size_t>(row) * stride, static_cast<float>(width), x, next, covered * direction);
            x = next;
        }
    }

    void CoverageRaster::Quadratic(CurvePoint from, CurvePoint control, CurvePoint to)
    {
        // Lines enough that none strays from the curve by more than a small part of a texel.
        const float bendX = from.X - 2.0f * control.X + to.X;
        const float bendY = from.Y - 2.0f * control.Y + to.Y;
        const float bend = bendX * bendX + bendY * bendY;
        if (bend < 1.0f / 3.0f)
        {
            Line(from, to);
            return;
        }
        const auto pieces = 1 + static_cast<std::uint32_t>(std::floor(std::sqrt(std::sqrt(3.0f * bend))));
        CurvePoint previous = from;
        for (std::uint32_t i = 1; i <= pieces; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(pieces);
            const float s = 1.0f - t;
            const CurvePoint next = { s * s * from.X + 2.0f * s * t * control.X + t * t * to.X, s * s * from.Y + 2.0f * s * t * control.Y + t * t * to.Y };
            Line(previous, next);
            previous = next;
        }
    }

    void CoverageRaster::Resolve()
    {
        for (std::uint32_t y = 0; y < height; ++y)
        {
            float* row = cells.data() + static_cast<std::size_t>(y) * stride;
            float sum = 0.0f;
            for (std::uint32_t x = 0; x < width; ++x)
            {
                sum += row[x];
                row[x] = std::min(std::abs(sum), 1.0f);
            }
        }
    }
}
