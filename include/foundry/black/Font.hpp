#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <runner/d3d/D3DLayout.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// The game's bitmap fonts (USA default.xbe), which Game::Fonts holds.
namespace black
{
    using foundry::Padding;

    // A character of a font.
    struct FontGlyph
    {
        float U, V, Width, Height, Left, Top, Advance;
        std::uint16_t Code;
        Padding<2> Unknown1E;
        // Whether the font's Spacing widens it.
        std::uint32_t Spaced;
        Padding<4> Unknown24;
    };

    static_assert(sizeof(FontGlyph) == 40 && offsetof(FontGlyph, Code) == 28 && offsetof(FontGlyph, Spaced) == 32);

    struct FOUNDRY_API Font
    {
        Padding<0x4> Unknown0;
        // The texture of the glyphs' bitmaps, DXT3 (the 2D batch's material while it draws
        // the font's text).
        GPointer<const runner::d3d::layout::Texture> Material;
        float ScaleX, ScaleY, Spacing, LineSpacing;
        Padding<4> Unknown18;
        // The last glyph, which a lookup that finds none returns.
        GPointer<const FontGlyph> Last;
        // The glyphs, sorted, by their codes' low 7 bits: each bucket's first.
        std::array<GPointer<const FontGlyph>, 128> Buckets;

        // The glyph of code, or Last.
        GPointer<const FontGlyph> glyph(std::uint16_t code) const noexcept;
    };

    static_assert(offsetof(Font, Material) == 0x4 && offsetof(Font, ScaleX) == 0x8 && offsetof(Font, Last) == 0x1C && offsetof(Font, Buckets) == 0x20);
}
