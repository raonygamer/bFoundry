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
    // One of the game's bitmap fonts, read from its memory: its glyphs, metrics and bitmap,
    // and the letters whose spacing GLYPH SPACING changes.
    struct FOUNDRY_API FontSource : BitmapFace
    {
        // The address of the bitmap's texels, which draws of the font's text sample.
        bjit::guest::Address Texels = 0;
        GPointer<const black::FontGlyph> TableEnd;
        std::multimap<GlyphCell, LetterTarget> Letters;

        // Reads font, whose bitmap is DXT3 of at most 256 by 256 texels; none otherwise.
        // On the title's thread, while it does not change the font.
        static std::optional<FontSource> capture(const black::Font& font);

        // Decodes the bitmap read by capture into Pixels, on any thread.
        void decodePixels();

    private:
        std::vector<std::byte> m_Blocks;
    };
}
