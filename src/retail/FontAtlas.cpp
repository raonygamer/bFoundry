#include "FontAtlas.hpp"
#include "render/GlyphRasterizer.hpp"
#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include <algorithm>
#include <bcdec.h>
#include <bit>
#include <cmath>
#include <map>
#include <vector>

namespace retail
{
    namespace
    {
        struct Pixel
        {
            std::uint8_t B, G, R, A;
        };
        constexpr unsigned s_PixelOffset = 128;
        bool artwork(std::uint16_t code)
        {
            switch (code)
            {
            case 0x00b0:
            case 0x00b2:
            case 0x00b3:
            case 0x00b9:
            case 0x250c:
            case 0x2510:
            case 0x2514:
            case 0x2518:
            case 0x25b2:
            case 0x25ba:
            case 0x25bc:
            case 0x25c4:
            case 0x2665:
                return true;
            default:
                return false;
            }
        }
        std::map<GlyphCell, CellSource> textCells(const Font& font, int width, int height)
        {
            std::map<GlyphCell, CellSource> cells;
            for (std::size_t bucket = 0; bucket < font.Buckets.size(); ++bucket)
            {
                auto next = font.Buckets[bucket];
                for (unsigned i = 0; next && next < font.Last && i < 256; ++i, ++next)
                {
                    const auto& g = *next;
                    if ((g.Code & 127) != bucket)
                        break;
                    if (!std::isfinite(g.U) || !std::isfinite(g.V) || !std::isfinite(g.Width) || !std::isfinite(g.Height) ||
                        g.U < 0 || g.V < 0 || g.Width <= 0 || g.Height <= 0 || g.U + g.Width > 1 || g.V + g.Height > 1)
                        continue;
                    GlyphCell cell{ int(std::lround(g.U * width)), int(std::lround(g.V * height)), int(std::lround(g.Width * width)), int(std::lround(g.Height * height)) };
                    if (cell.W <= 0 || cell.H <= 0 || cell.X + cell.W > width || cell.Y + cell.H > height)
                        continue;
                    auto [it, inserted] = cells.try_emplace(cell, CellSource{ g.Code, {} });
                    auto& source = it->second;
                    // The retail atlas aliases lowercase to capitals. The shared image determines its form.
                    if (artwork(g.Code) || (!inserted && !artwork(source.Code) && g.Code < source.Code))
                        source.Code = g.Code;
                    WORD type{};
                    const WCHAR character = g.Code;
                    if (GetStringTypeW(CT_CTYPE1, &character, 1, &type) && (type & C1_ALPHA))
                        source.Letters.push_back({ next, g.Code });
                }
            }
            return cells;
        }
        std::vector<Pixel> originalPixels(const std::uint8_t* bytes, int w, int h)
        {
            std::vector<Pixel> pixels(w * h);
            for (int y = 0; y < h; y += 4)
                for (int x = 0; x < w; x += 4)
                {
                    std::uint8_t rgba[4][4][4];
                    bcdec_bc2(bytes, rgba, 16);
                    bytes += 16;
                    for (int row = 0; row < 4; ++row)
                        for (int col = 0; col < 4; ++col)
                        {
                            auto& p = rgba[row][col];
                            pixels[(y + row) * w + x + col] = { p[2], p[1], p[0], p[3] };
                        }
                }
            return pixels;
        }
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
    std::uint32_t FontAtlas::publish(const Font& font)
    {
        m_TableEnd = font.Last;
        for (auto& letter : m_Letters)
        {
            auto& glyph = *letter.Target.Record;
            if (glyph.Code != letter.Target.Code)
                continue;
            letter.OriginalLeft = glyph.Left;
            letter.OriginalAdvance = glyph.Advance;
            glyph.Left = letter.Left;
            glyph.Advance = letter.Advance;
            letter.Applied = true;
        }
        m_Published = true;
        return m_Address;
    }
    void FontAtlas::restore(const Font* font)
    {
        if (!font || font->Last != m_TableEnd)
            return;
        for (const auto& letter : m_Letters)
        {
            if (!letter.Applied)
                continue;
            auto& glyph = *letter.Target.Record;
            if (glyph.Code == letter.Target.Code && glyph.Left == letter.Left && glyph.Advance == letter.Advance)
            {
                glyph.Left = letter.OriginalLeft;
                glyph.Advance = letter.OriginalAdvance;
            }
        }
    }
    FontAtlas::~FontAtlas()
    {
        if (m_Published)
            m_Memory.retireResource(m_Address);
        else if (m_Address)
            m_Memory.free(m_Address);
    }
    std::optional<FontSource> FontSource::capture(const Font& font, const blackout::GuestGraphicsMemory& memory)
    {
        if (!font.Material || !font.Last)
            return {};
        const auto descriptor = *font.Material;
        const int w = 1 << ((descriptor.Format >> 20) & 15), h = 1 << ((descriptor.Format >> 24) & 15);
        if ((descriptor.Common & 0x70000) != 0x40000 || ((descriptor.Format >> 8) & 255) != 0x0e || w > 256 || h > 256 || w < 4 || h < 4 || !descriptor.Data)
            return {};
        auto bytes = blackout::GPointer<const std::uint8_t>(memory.virtualAddress(descriptor.Data)).resolve();
        return FontSource{ descriptor, w, h, textCells(font, w, h), { bytes, bytes + w * h } };
    }
    std::unique_ptr<FontAtlas> FontAtlas::create(const blackout::GuestGraphicsMemory& memory, const FontSource& source, const fonts::FontFace& face, IDWriteFactory2& factory, unsigned scale)
    {
        if (!std::has_single_bit(scale) || scale > 8)
            return {};
        const int w = source.Width, h = source.Height;
        auto pixels = originalPixels(source.BC2.data(), w, h);
        std::vector<bool> replaced(w * h);
        const int width = w * scale, height = h * scale;
        auto atlas = std::unique_ptr<FontAtlas>(new FontAtlas(memory));
        atlas->m_Address = memory.allocate(s_PixelOffset + width * height * sizeof(Pixel), 128);
        if (!atlas->m_Address)
            return {};
        blackout::GPointer<Texture> header(atlas->m_Address);
        const auto buffer = blackout::GPointer<Pixel>(atlas->m_Address + s_PixelOffset);
        *header = { 0x40001, memory.physicalAddress(buffer.address()), 0,
                    std::uint32_t((source.Descriptor.Format & 0xffu) | (0x06u << 8) | (1u << 16) | (std::countr_zero(unsigned(width)) << 20) | (std::countr_zero(unsigned(height)) << 24)), 0 };
        const auto xs = mortonAxis(width, height, false), ys = mortonAxis(height, width, true);
        auto* dest = buffer.resolve();
        unsigned outlines{};
        for (const auto& [cell, entry] : source.Cells)
        {
            blackout::GlyphMetrics metrics{};
            if (artwork(entry.Code) || !face.glyph(entry.Code, 1.f, metrics))
                continue;
            const auto ink = metrics.Ink;
            if (ink.Right <= ink.Left || ink.Bottom <= ink.Top)
                continue;
            const float xScale = cell.W * scale / (ink.Right - ink.Left), yScale = cell.H * scale / (ink.Bottom - ink.Top);
            // Fit the outline to the original texture cell and preserve the vertical metrics.
            const DWRITE_MATRIX transform{ xScale / yScale, 0, 0, 1, -ink.Left * xScale, -ink.Top * yScale };
            auto mask = fonts::GlyphRasterizer::render(factory, *face.Face.Get(), metrics.Index, yScale, false, &transform);
            if (!mask || mask->Coverage.empty())
                continue;
            for (int y = 0; y < cell.H; ++y) std::fill_n(replaced.begin() + (cell.Y + y) * w + cell.X, cell.W, true);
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
            // One authored atlas texel between the ink edges, independent of output density.
            if (right > left)
            {
                const float bearing = .5f / w - float(left) / width;
                const float advance = 1.f / w + float(right - left) / width;
                for (const auto& target : entry.Letters)
                    atlas->m_Letters.push_back({ target, bearing, advance });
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
