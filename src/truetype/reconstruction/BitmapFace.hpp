#pragma once
#include <compare>
#include <cstdint>
#include <map>
#include <vector>

namespace fonts
{
    struct GlyphCell
    {
        int X{}, Y{}, W{}, H{};
        auto operator<=>(const GlyphCell&) const = default;
    };

    struct BitmapGlyph
    {
        GlyphCell Cell;
        float Left{}, Top{}, Advance{};
        bool Artwork{};
    };

    struct BitmapPixel
    {
        std::uint8_t B, G, R, A;
    };

    struct BitmapFace
    {
        int Width{}, Height{};
        float ScaleX{}, ScaleY{}, Spacing{}, LineSpacing{};
        std::map<std::uint16_t, BitmapGlyph> Glyphs;
        std::vector<BitmapPixel> Pixels;
        float baseline() const;
    };
}
