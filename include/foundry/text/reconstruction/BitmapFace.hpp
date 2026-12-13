#pragma once

#include <compare>
#include <cstdint>
#include <foundry/Export.hpp>
#include <map>
#include <vector>

namespace foundry::text
{
    /// Rectangle occupied by one glyph in a bitmap atlas.
    struct FOUNDRY_API GlyphCell
    {
        int X = {}, ///< First atlas column.
            Y = {}, ///< First atlas row.
            W = {}, ///< Width in texels.
            H = {}; ///< Height in texels.
        /// Orders rectangles lexicographically for trace reuse.
        ///
        /// @return Ordering by origin, then width and height.
        auto operator<=>(const GlyphCell&) const = default;
    };

    /// Layout and source pixels for a character in the title font.
    struct FOUNDRY_API BitmapGlyph
    {
        GlyphCell Cell;    ///< Atlas rectangle, possibly empty for whitespace.
        float Left = {},   ///< Left bearing in atlas widths.
            Top = {},      ///< Top offset in atlas heights.
            Advance = {};  ///< Pen advance in atlas widths.
        bool Artwork = {}; ///< True for embedded art excluded from outline reconstruction.
        /// Compares the source rectangle and layout data.
        ///
        /// @return True if all metrics and the artwork flag also agree.
        bool operator==(const BitmapGlyph&) const = default;
    };

    /// One atlas texel in BGRA byte order.
    struct FOUNDRY_API BitmapPixel
    {
        std::uint8_t B, ///< Blue intensity.
            G,          ///< Green intensity.
            R,          ///< Red intensity.
            A;          ///< Ink coverage, from zero to 255.
        /// Compares all color channels and alpha.
        ///
        /// @return True for identical texels.
        bool operator==(const BitmapPixel&) const = default;
    };

    /// Owned copy of the bitmap atlas, character map and text metrics.
    struct FOUNDRY_API BitmapFace
    {
        int Width = {},                              ///< Atlas width in texels.
            Height = {};                             ///< Atlas height in texels.
        float ScaleX = {},                           ///< Layout width per atlas width.
            ScaleY = {},                             ///< Layout height per atlas height.
            Spacing = {},                            ///< Character spacing from the title font.
            LineSpacing = {};                        ///< Vertical distance between lines.
        std::map<std::uint16_t, BitmapGlyph> Glyphs; ///< Glyph records indexed by 16-bit character code.
        std::vector<BitmapPixel> Pixels;             ///< Texels in row-major order starting at the upper left.
        /// Compares font metrics, characters and atlas content.
        ///
        /// @return True for equal faces, including all texels.
        bool operator==(const BitmapFace&) const = default;
        /// Estimates the baseline from the bottoms of nonempty Latin capitals.
        ///
        /// @return Upper median in scaled layout units, or line spacing if no capitals qualify.
        float GetBaseline() const;
    };
}
