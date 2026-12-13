#include <algorithm>
#include <bit>
#include <cmath>
#include <foundry/text/GlyphBatch.hpp>

namespace foundry::text
{
    namespace
    {
        bool sameCorner(const GlyphBatch::Vertex& a, const GlyphBatch::Vertex& b)
        {
            return a.X == b.X && a.Y == b.Y && a.U == b.U && a.V == b.V;
        }
    }

    void GlyphBatch::add(GlyphCell cell)
    {
        m_Cells.insert(cell);
        const auto extent = static_cast<unsigned>(std::max(cell.W, cell.H)) + 4 * Margin;
        m_TileExtent = std::max(m_TileExtent, std::bit_ceil(extent));
    }

    void GlyphBatch::expandTriangle(const Vertex* triangle, Vertex* output, std::optional<GlyphCell>& previous) const
    {
        // Three UV corners identify the whole glyph, including a strip split at
        // a batch boundary. The two position vectors retain any stage transform.
        for (unsigned i = 0; i < 3; ++i)
        {
            const Vertex& origin = triangle[i];
            auto* x = &triangle[(i + 1) % 3];
            auto* y = &triangle[(i + 2) % 3];
            if (x->V != origin.V)
                std::swap(x, y);
            if (x->V != origin.V || y->U != origin.U || x->U == origin.U || y->V == origin.V)
                continue;
            const float left = std::min(origin.U, x->U) * m_Width, top = std::min(origin.V, y->V) * m_Height;
            const float width = std::abs(x->U - origin.U) * m_Width, height = std::abs(y->V - origin.V) * m_Height;
            if (!(left >= 0 && top >= 0 && left + width <= m_Width && top + height <= m_Height))
                return;
            const GlyphCell cell = { int(left), int(top), int(width), int(height) };
            if (left != cell.X || top != cell.Y || width != cell.W || height != cell.H)
                return;
            if (previous != cell)
            {
                if (!m_Cells.contains(cell))
                    return;
                previous = cell;
            }
            constexpr float MarginTexels = Margin;
            const float u = MarginTexels / ((x->U - origin.U) * m_Width), v = MarginTexels / ((y->V - origin.V) * m_Height);
            if ((x->X - origin.X) * (y->Y - origin.Y) == (x->Y - origin.Y) * (y->X - origin.X))
                return;
            for (unsigned j = 0; j < 3; ++j)
            {
                const auto& point = triangle[j];
                auto& dest = output[j];
                const float sideX = point.U * m_Width == left ? -1.f : 1.f;
                const float sideY = point.V * m_Height == top ? -1.f : 1.f;
                dest.X = point.X + sideX * u * (x->X - origin.X) + sideY * v * (y->X - origin.X);
                dest.Y = point.Y + sideX * u * (x->Y - origin.Y) + sideY * v * (y->Y - origin.Y);
                // The integer part selects the original cell even in its fringe.
                dest.U = 2 + left + (point.U * m_Width - left + 2 * MarginTexels + sideX * MarginTexels) / m_TileExtent;
                dest.V = 2 + top + (point.V * m_Height - top + 2 * MarginTexels + sideY * MarginTexels) / m_TileExtent;
            }
            return;
        }
    }

    void GlyphBatch::expand(std::uint32_t primitive, std::span<const Vertex> original, std::span<Vertex> output) const
    {
        std::optional<GlyphCell> previous;
        const auto count = original.size();
        for (unsigned i = 0; i + 2 < count; ++i)
            if (primitive == black::Batch2D::Strip || i % 4 < 2)
                expandTriangle(original.data() + i, output.data() + i, previous);
        // Strip connectors repeat endpoint vertices. Keep them degenerate.
        if (primitive == black::Batch2D::Strip)
            for (unsigned i = 0; i < count;)
            {
                unsigned end = i + 1, expanded = i;
                while (end < count && sameCorner(original[i], original[end]))
                {
                    if (output[end].U >= 2)
                        expanded = end;
                    ++end;
                }
                if (end > i + 1 && output[expanded].U >= 2)
                    for (auto j = i; j < end; ++j)
                    {
                        output[j].X = output[expanded].X;
                        output[j].Y = output[expanded].Y;
                        output[j].U = output[expanded].U;
                        output[j].V = output[expanded].V;
                    }
                i = end;
            }
    }
}
