#include "FontSource.hpp"
#include <windows.h>
#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include <algorithm>
#include <bcdec.h>
#include <cmath>

namespace retail
{
    namespace
    {
        using Pixel = BitmapPixel;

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
    }

    float FontSource::baseline() const
    {
        std::vector<float> bottoms;
        for (auto& [code, glyph] : Glyphs)
            if (code >= 'A' && code <= 'Z' && glyph.Cell.H)
                bottoms.push_back(glyph.Top * ScaleY + glyph.Cell.H * ScaleY / Height);
        if (bottoms.empty())
            return LineSpacing;
        const auto mid = bottoms.begin() + bottoms.size() / 2;
        std::nth_element(bottoms.begin(), mid, bottoms.end());
        return *mid;
    }

    std::optional<FontSource> FontSource::capture(const blackout::ModAPI& api, const Font& font, Texture descriptor, const blackout::GuestGraphicsMemory& memory)
    {
        const int w = 1 << ((descriptor.Format >> 20) & 15), h = 1 << ((descriptor.Format >> 24) & 15);
        if (!font.Last || (descriptor.Common & 0x70000) != 0x40000 || ((descriptor.Format >> 8) & 255) != 0x0e || !descriptor.Data || w < 4 || h < 4 || w > 256 || h > 256)
            return {};
        for (float value : { font.ScaleX, font.ScaleY, font.LineSpacing, font.Spacing })
            if (!std::isfinite(value) || value <= 0 || value > 64)
                return {};
        std::vector<std::uint8_t> compressed(w * h);
        if (!api.readGuest(memory.virtualAddress(descriptor.Data), compressed.data(), compressed.size()))
            return {};
        FontSource source;
        source.Width = w;
        source.Height = h;
        source.Descriptor = descriptor;
        source.TableEnd = font.Last;
        source.ScaleX = font.ScaleX;
        source.ScaleY = font.ScaleY;
        source.LineSpacing = font.LineSpacing;
        source.Pixels = originalPixels(compressed.data(), w, h);
        for (unsigned bucket = 0; bucket < font.Buckets.size(); ++bucket)
        {
            auto address = font.Buckets[bucket].address();
            if (!address || address >= font.Last.address())
                continue;
            auto count = std::min(256u, (font.Last.address() - address) / static_cast<unsigned>(sizeof(Glyph)));
            for (unsigned i = 0; i < count; ++i, address += sizeof(Glyph))
            {
                Glyph g{};
                if (!api.readGuest(address, &g, sizeof(g)) || (g.Code & 127) != bucket)
                    break;
                if (!std::isfinite(g.Left) || !std::isfinite(g.Advance) || !std::isfinite(g.Top) || std::abs(g.Left) > 1 || g.Advance < 0 || g.Advance > 1 || std::abs(g.Top) > 1)
                    continue;
                GlyphCell cell{};
                if (g.Code != 32 && g.Code != 160)
                {
                    if (!std::isfinite(g.U) || !std::isfinite(g.V) || !std::isfinite(g.Width) || !std::isfinite(g.Height) || g.U < 0 || g.V < 0 || g.Width <= 0 || g.Height <= 0 || g.U + g.Width > 1 || g.V + g.Height > 1)
                        continue;
                    cell = { int(std::lround(g.U * w)), int(std::lround(g.V * h)), int(std::lround(g.Width * w)), int(std::lround(g.Height * h)) };
                    if (cell.W <= 0 || cell.H <= 0 || cell.X + cell.W > w || cell.Y + cell.H > h)
                        continue;
                }
                WORD type{};
                const WCHAR character = g.Code;
                if (cell.W && GetStringTypeW(CT_CTYPE1, &character, 1, &type) && (type & C1_ALPHA))
                    source.Letters.emplace(cell, LetterTarget{ blackout::GPointer<Glyph>(address), font.Buckets[bucket], g.Code, g.Left, g.Advance });
                source.Glyphs.try_emplace(g.Code, BitmapGlyph{ cell, g.Left, g.Top, artwork(g.Code) });
            }
        }
        if (source.Glyphs.empty())
            return {};
        return source;
    }
}
