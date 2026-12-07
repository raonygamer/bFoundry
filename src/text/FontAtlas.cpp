#include <foundry/text/FontAtlas.hpp>

#include <algorithm>
#include <cmath>
#include <set>

namespace foundry::text
{
    namespace
    {
        constexpr std::uint32_t MostRows = 4096;

        // A point's coordinate in texels, as the record keeps it.
        std::uint32_t coordinate(float value)
        {
            return static_cast<std::uint32_t>(std::clamp(std::lround((value + 1.0f) * 128.0f), 0l, 65535l));
        }
    }

    std::unique_ptr<FontAtlas> FontAtlas::create(const FontSource& source, const FontFace& face)
    {
        const int w = source.Width;
        const int h = source.Height;
        const float baseline = source.baseline();
        const float scaleX = static_cast<float>(w) / source.ScaleX;
        const float scaleY = static_cast<float>(h) / source.ScaleY;
        std::unique_ptr<FontAtlas> atlas(new FontAtlas(source));
        std::vector<std::uint32_t>& data = atlas->m_Texels;
        data.assign(static_cast<std::size_t>(1 + 2 * h) * w, 0);
        for (std::size_t i = 0; i < source.Pixels.size(); ++i)
        {
            const BitmapPixel& p = source.Pixels[i];
            data[w + i] = std::uint32_t{ p.B } | std::uint32_t{ p.G } << 8 | std::uint32_t{ p.R } << 16 | std::uint32_t{ p.A } << 24;
        }
        // Cells drawn as pictures, and those another glyph already took, keep their pixels.
        std::set<GlyphCell> reserved;
        for (const auto& [code, glyph] : source.Glyphs)
        {
            if (glyph.Artwork)
            {
                reserved.insert(glyph.Cell);
            }
        }
        const std::size_t initial = data.size();
        std::vector<Quadratic> segments;
        for (const auto& [code, glyph] : source.Glyphs)
        {
            const GlyphCell& cell = glyph.Cell;
            GlyphInk ink;
            if (!cell.W || reserved.contains(cell) || !face.glyph(code, ink) || !face.curves(ink.Index, segments) || !(ink.Right > ink.Left && ink.Bottom > ink.Top))
            {
                continue;
            }
            const float left = -glyph.Left * static_cast<float>(w);
            const float top = (baseline / source.ScaleY - glyph.Top) * static_cast<float>(h);
            const float originX = static_cast<float>(cell.X) + left;
            const float originY = static_cast<float>(cell.Y) + top;
            reserved.insert(cell);
            atlas->m_Batch.add(cell);
            const auto record = static_cast<std::uint32_t>(data.size());
            data.push_back(static_cast<std::uint32_t>(segments.size()));
            for (const Quadratic& curve : segments)
            {
                for (const CurvePoint& point : { curve.Start, curve.Control, curve.End })
                {
                    data.push_back(coordinate(originX + point.X * scaleX / FontFace::Em) | coordinate(originY + point.Y * scaleY / FontFace::Em) << 16);
                }
            }
            for (int y = cell.Y; y < cell.Y + cell.H; ++y)
            {
                std::fill_n(data.begin() + (1 + h + y) * w + cell.X, cell.W, record);
            }
            const auto [first, last] = source.Letters.equal_range(cell);
            for (auto it = first; it != last; ++it)
            {
                atlas->m_Spacing.add(it->second, source, cell, left + ink.Left * scaleX, left + ink.Right * scaleX);
            }
        }
        if (data.size() == initial)
        {
            return nullptr;
        }
        data.front() = static_cast<std::uint32_t>(h) | atlas->m_Batch.tileExtent() << 16;
        const auto rows = static_cast<std::uint32_t>((data.size() + w - 1) / w);
        if (rows > MostRows)
        {
            return nullptr;
        }
        data.resize(static_cast<std::size_t>(rows) * w, 0);
        atlas->m_Width = static_cast<std::uint32_t>(w);
        atlas->m_Height = rows;
        return atlas;
    }
}
