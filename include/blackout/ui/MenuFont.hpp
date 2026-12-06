#pragma once

#include <blackout/Export.hpp>

#include <blackout/game/Address.hpp>

#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

#include <brunner/d3d/D3DLayout.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// The game's bitmap fonts (USA default.xbe), as far as measuring text goes.
namespace blackout::ui
{
    // A character of a font.
    struct Glyph
    {
        float U, V, Width, Height, Left, Top, Advance;
        std::uint16_t Code;
        Padding<2> Unknown1E;
        // Whether the font's Spacing widens it.
        std::uint32_t Spaced;
        Padding<4> Unknown24;
    };

    static_assert(sizeof(Glyph) == 40 && offsetof(Glyph, Code) == 28 && offsetof(Glyph, Spaced) == 32);

    struct BLACKOUT_API Font
    {
        Padding<0x4> Unknown0;
        // The texture of the glyphs' bitmaps, DXT3 (the 2D batch's material while it draws
        // the font's text).
        GPointer<const brunner::d3d::layout::Texture> Material;
        float ScaleX, ScaleY, Spacing, LineSpacing;
        Padding<4> Unknown18;
        // The last glyph, which a lookup that finds none returns.
        GPointer<const Glyph> Last;
        // The glyphs, sorted, by their codes' low 7 bits: each bucket's first.
        std::array<GPointer<const Glyph>, 128> Buckets;

        // The glyph of code, or Last.
        GPointer<const Glyph> glyph(std::uint16_t code) const noexcept;
    };

    static_assert(offsetof(Font, Material) == 0x4 && offsetof(Font, ScaleX) == 0x8 && offsetof(Font, Last) == 0x1C && offsetof(Font, Buckets) == 0x20);

    // The fonts the game loads, of which the font lookup at 0x13CD0 searches two.
    struct BLACKOUT_API GameFonts
    {
        static constexpr game::Address Current = { 0x002D45F0 };

        Padding<0x2107C> Unknown0;
        std::array<GPointer<const Font>, 2> Fonts;

        // The menus' font: the second, or the first where there is no second; null while
        // the game has none.
        static GPointer<const Font> menu() noexcept;
    };

    static_assert(offsetof(GameFonts, Fonts) == 0x2107C);

    // The width text, UTF-8, takes in font, in the font's units, as the game lays a line out.
    BLACKOUT_API float measure(GPointer<const Font> font, std::string_view text) noexcept;
}
