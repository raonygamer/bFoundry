#pragma once
#include "LetterSpacing.hpp"
#include "core/game/GameFonts.hpp"
#include <blackout/GuestGraphicsMemory.hpp>
#include <compare>
#include <map>
#include <optional>
#include <vector>

namespace retail
{
    struct GlyphCell
    {
        int X{}, Y{}, W{}, H{};
        auto operator<=>(const GlyphCell&) const = default;
    };

    struct BitmapGlyph
    {
        GlyphCell Cell;
        bool Artwork;
    };

    struct BitmapPixel
    {
        std::uint8_t B, G, R, A;
    };

    struct FontSource
    {
        int Width{}, Height{};
        Texture Descriptor{};
        blackout::GPointer<Glyph> TableEnd;
        std::map<std::uint16_t, BitmapGlyph> Glyphs;
        std::vector<BitmapPixel> Pixels;
        std::multimap<GlyphCell, LetterTarget> Letters;
        static std::optional<FontSource> capture(const blackout::ModAPI& api, const Font& font, Texture descriptor, const blackout::GuestGraphicsMemory& memory);
    };
}
