#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/LetterSpacing.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

#include <foundry/ui/MenuFont.hpp>

#include <cstddef>
#include <map>
#include <optional>
#include <vector>

namespace foundry::text
{
    /// One of the game's bitmap fonts, read from its memory: its glyphs, metrics and bitmap, and the letters
    /// whose spacing GLYPH SPACING changes.
    struct FOUNDRY_API FontSource : BitmapFace
    {
        /// The address of the bitmap's texels, which draws of the font's text sample.
        bjit::guest::Address Texels = 0;
        GPointer<const black::FontGlyph> TableEnd;      ///< Guest boundary used to detect glyph table replacement.
        std::multimap<GlyphCell, LetterTarget> Letters; ///< Spacing targets grouped by bitmap cell including aliases.

        /// Copies compressed pixels and validated glyph metadata for later reconstruction.
        ///
        /// @note Call on the title thread while the game's font is stable. The captured GPU data address refers
        ///       to the original DXT3 texture.
        /// @param font Loaded game font with DXT3 dimensions between 4 and 256 on each axis.
        /// @return A snapshot or no value for an unavailable font, unsupported texture, invalid scales or empty
        ///         glyph set.
        static std::optional<FontSource> Capture(const black::Font& font);

        /// Expands captured DXT3 blocks into Pixels and releases compressed storage.
        ///
        /// @note May run on a worker with exclusive access to the captured data.
        void DecodePixels();

    private:
        std::vector<std::byte> blocks; ///< Owned compressed texture copy retained until decoding.
    };
}
