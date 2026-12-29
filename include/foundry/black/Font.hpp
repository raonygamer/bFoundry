#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <foundry/host/d3d/D3DLayout.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// The game's bitmap fonts (USA default.xbe), which Game::Fonts holds.

namespace black
{
    using foundry::Padding;

    /// A character of a font.
    struct FontGlyph
    {
        float U,              ///< Horizontal texture origin.
            V,                ///< Vertical texture origin.
            Width,            ///< Width of the glyph bitmap.
            Height,           ///< Height of the glyph bitmap.
            Left,             ///< Horizontal placement offset.
            Top,              ///< Vertical placement offset.
            Advance;          ///< Pen movement for the next character.
        std::uint16_t Code;   ///< UTF-16 code unit used to select this glyph.
        Padding<2> Unknown1E; ///< Unmapped bytes before Spaced.
        /// Whether the font's Spacing widens it.
        std::uint32_t Spaced;
        Padding<4> Unknown24; ///< Unmapped bytes to the end of FontGlyph.
    };

    static_assert(sizeof(FontGlyph) == 40 && offsetof(FontGlyph, Code) == 28 && offsetof(FontGlyph, Spaced) == 32);

    /// Bitmap texture, layout metrics and lookup buckets for one of the game's fonts.
    struct FOUNDRY_API Font
    {
        Padding<0x4> Unknown0; ///< Unmapped bytes before Material.
        /// The texture of the glyphs' bitmaps, DXT3 (the 2D batch's material while it draws the font's text).
        GPointer<const foundry::host::d3d::layout::Texture> Material;
        float ScaleX,         ///< Horizontal glyph scale.
            ScaleY,           ///< Vertical glyph scale.
            Spacing,          ///< Width multiplier for spaced glyphs.
            LineSpacing;      ///< Vertical spacing between lines.
        Padding<4> Unknown18; ///< Unmapped bytes before Last.
        /// The last glyph, which a lookup that finds none returns.
        GPointer<const FontGlyph> Last;
        /// The glyphs, sorted, by their codes' low 7 bits: each bucket's first.
        std::array<GPointer<const FontGlyph>, 128> Buckets;

        /// Searches up to 1024 entries in one bucket.
        ///
        /// @param code UTF-16 code unit to look up.
        /// @return The matching glyph, or Last when the search ends without a match.
        GPointer<const FontGlyph> Glyph(std::uint16_t code) const noexcept;
    };

    static_assert(offsetof(Font, Material) == 0x4 && offsetof(Font, ScaleX) == 0x8 && offsetof(Font, Last) == 0x1C && offsetof(Font, Buckets) == 0x20);
}
