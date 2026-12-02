#pragma once
#include "truetype/fonts/FontEngine.hpp"
#include <vector>

namespace fonts
{
    struct PlacedGlyph
    {
        float X, Y;
        std::uint16_t Index;
    };

    struct GlyphRun
    {
        ComPtr<IDWriteFontFace> Face;
        float Size;
        bool Sideways;
        std::vector<PlacedGlyph> Glyphs;
    };

    class GlyphPlacement
    {
    public:
        static bool collect(IDWriteFactory5& factory, IDWriteTextLayout& layout, std::vector<GlyphRun>& result);
    };
}
