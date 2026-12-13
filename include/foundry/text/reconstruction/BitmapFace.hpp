#pragma once

#include <compare>
#include <cstdint>
#include <foundry/Export.hpp>
#include <map>
#include <vector>

namespace foundry::text
{
    struct FOUNDRY_API GlyphCell
    {
        int X = {}, Y = {}, W = {}, H = {};
        auto operator<=>(const GlyphCell&) const = default;
    };

    struct FOUNDRY_API BitmapGlyph
    {
        GlyphCell Cell;
        float Left = {}, Top = {}, Advance = {};
        bool Artwork = {};
        bool operator==(const BitmapGlyph&) const = default;
    };

    struct FOUNDRY_API BitmapPixel
    {
        std::uint8_t B, G, R, A;
        bool operator==(const BitmapPixel&) const = default;
    };

    struct FOUNDRY_API BitmapFace
    {
        int Width = {}, Height = {};
        float ScaleX = {}, ScaleY = {}, Spacing = {}, LineSpacing = {};
        std::map<std::uint16_t, BitmapGlyph> Glyphs;
        std::vector<BitmapPixel> Pixels;
        bool operator==(const BitmapFace&) const = default;
        float GetBaseline() const;
    };
}
