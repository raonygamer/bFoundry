#pragma once
#include <compare>
#include <cstdint>
#include <map>
#include <vector>

namespace blackout::text
{
    struct GlyphCell
    {
        int X = {}, Y = {}, W = {}, H = {};
        auto operator<=>(const GlyphCell&) const = default;
    };

    struct BitmapGlyph
    {
        GlyphCell Cell;
        float Left = {}, Top = {}, Advance = {};
        bool Artwork = {};
        bool operator==(const BitmapGlyph&) const = default;
    };

    struct BitmapPixel
    {
        std::uint8_t B, G, R, A;
        bool operator==(const BitmapPixel&) const = default;
    };

    struct BitmapFace
    {
        int Width = {}, Height = {};
        float ScaleX = {}, ScaleY = {}, Spacing = {}, LineSpacing = {};
        std::map<std::uint16_t, BitmapGlyph> Glyphs;
        std::vector<BitmapPixel> Pixels;
        bool operator==(const BitmapFace&) const = default;
        float baseline() const;
    };
}
