#include "FontAtlas.hpp"
#include "truetype/render/GlyphRasterizer.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <set>
#include <vector>

namespace retail
{
    namespace
    {
        using Pixel = fonts::BitmapPixel;
        constexpr unsigned s_PixelOffset = 128;

        std::vector<unsigned> mortonAxis(unsigned length, unsigned other, bool vertical)
        {
            std::vector<unsigned> offsets(length);
            unsigned outBit = 0;
            for (unsigned bit = 1; bit < length; bit <<= 1)
            {
                if (vertical && bit < other)
                    ++outBit;
                for (unsigned i = 0; i < length; ++i)
                    if (i & bit)
                        offsets[i] |= 1u << outBit;
                ++outBit;
                if (!vertical && bit < other)
                    ++outBit;
            }
            return offsets;
        }

        Pixel mix(Pixel a, Pixel b, unsigned amount, unsigned units)
        {
            auto channel = [&](unsigned x, unsigned y)
            {
                return std::uint8_t((x * (units - amount) + y * amount + units / 2) / units);
            };
            return { channel(a.B, b.B), channel(a.G, b.G), channel(a.R, b.R), channel(a.A, b.A) };
        }
    }

    std::uint32_t FontAtlas::publish()
    {
        m_Published = true;
        return m_Address;
    }

    FontAtlas::~FontAtlas()
    {
        if (m_Published)
            m_Memory.retireResource(m_Address);
        else if (m_Address)
            m_Memory.free(m_Address);
    }

    std::unique_ptr<FontAtlas> FontAtlas::create(const blackout::GuestGraphicsMemory& memory, const FontSource& source, const fonts::FontFace& face, IDWriteFactory2& factory, unsigned scale)
    {
        if (!std::has_single_bit(scale) || scale > 8)
            return {};
        const int w = source.Width, h = source.Height;
        const auto& pixels = source.Pixels;
        std::vector<bool> replaced(w * h);
        const int width = w * scale, height = h * scale;
        auto atlas = std::unique_ptr<FontAtlas>(new FontAtlas(memory, source.TableEnd));
        atlas->m_Address = memory.allocate(s_PixelOffset + width * height * sizeof(Pixel), 128);
        if (!atlas->m_Address)
            return {};
        blackout::GPointer<Texture> header(atlas->m_Address);
        const auto buffer = blackout::GPointer<Pixel>(atlas->m_Address + s_PixelOffset);
        *header = { 0x40001, memory.physicalAddress(buffer.address()), 0,
                    std::uint32_t((source.Descriptor.Format & 0xffu) | (0x06u << 8) | (1u << 16) | (std::countr_zero(unsigned(width)) << 20) | (std::countr_zero(unsigned(height)) << 24)), 0 };
        const auto xs = mortonAxis(width, height, false), ys = mortonAxis(height, width, true);
        auto* dest = buffer.resolve();
        std::fill_n(dest, std::size_t(width) * height, Pixel{});
        unsigned outlines{};
        std::set<fonts::GlyphCell> artworkCells, rendered;
        for (auto& [code, g] : source.Glyphs)
            if (g.Artwork)
                artworkCells.insert(g.Cell);
        const float emPixels = scale * h / source.ScaleY;
        const float horizontal = scale * w / source.ScaleX;
        const float baseline = source.baseline();
        for (const auto& [code, g] : source.Glyphs)
        {
            const auto& cell = g.Cell;
            if (!cell.W || artworkCells.contains(cell) || rendered.contains(cell))
                continue;
            blackout::GlyphMetrics metrics{};
            if (!face.glyph(code, 1.f, metrics))
                continue;
            const DWRITE_MATRIX transform{ horizontal / emPixels, 0, 0, 1, -g.Left * w * scale, (baseline - g.Top * source.ScaleY) * emPixels };
            auto mask = fonts::GlyphRasterizer::render(factory, *face.Face.Get(), metrics.Index, emPixels, false, &transform);
            if (!mask || mask->Coverage.empty())
                continue;
            for (int y = 0; y < cell.H; ++y) std::fill_n(replaced.begin() + (cell.Y + y) * w + cell.X, cell.W, true);
            rendered.insert(cell);
            int left = cell.W * int(scale), right = 0;
            for (int y = 0; y < cell.H * int(scale); ++y)
            {
                const int row = y - mask->Bounds.top;

                for (int x = 0; x < cell.W * int(scale); ++x)
                {
                    const int col = x - mask->Bounds.left;
                    const auto alpha = (row >= 0 && row < int(mask->height()) && col >= 0 && col < int(mask->width())) ? mask->Coverage[std::size_t(row) * mask->width() + col] : std::uint8_t{};
                    if (alpha >= 128)
                    {
                        left = std::min(left, x);
                        right = std::max(right, x + 1);
                    }
                    dest[xs[cell.X * scale + x] | ys[cell.Y * scale + y]] = { 255, 255, 255, alpha };
                }
            }
            if (left < right)
            {
                const auto [first, last] = source.Letters.equal_range(cell);
                for (auto it = first; it != last; ++it)
                    atlas->m_Spacing.add(it->second, left, right, w, width);
            }
            ++outlines;
        }
        if (!outlines)
            return {};
        const auto units = scale * 2;
        for (int y = 0; y < height; ++y)
        {
            const int fy = std::max(0, 2 * y + 1 - int(scale)), y0 = std::min(h - 1, fy / int(units)), y1 = std::min(y0 + 1, h - 1);
            for (int x = 0; x < width; ++x)
            {
                if (replaced[(y / scale) * w + x / scale])
                    continue;
                const int fx = std::max(0, 2 * x + 1 - int(scale)), x0 = std::min(w - 1, fx / int(units)), x1 = std::min(x0 + 1, w - 1);
                auto at = [&](int xx, int yy)
                {
                    return replaced[yy * w + xx] ? Pixel{} : pixels[yy * w + xx];
                };
                const auto a = at(x0, y0), b = at(x1, y0), c = at(x0, y1), d = at(x1, y1);
                if (!(a.A | b.A | c.A | d.A))
                    continue;
                dest[xs[x] | ys[y]] = mix(mix(a, b, fx % units, units), mix(c, d, fx % units, units), fy % units, units);
            }
        }
        return atlas;
    }
}
