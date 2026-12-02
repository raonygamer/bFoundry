#pragma once
#include "LetterSpacing.hpp"
#include "core/game/GameFonts.hpp"
#include "truetype/reconstruction/BitmapFace.hpp"
#include <blackout/GuestGraphicsMemory.hpp>
#include <map>
#include <optional>
#include <vector>

namespace retail
{
    enum class FontOrigin
    {
        File,
        Reconstructed
    };

    struct FontSource : fonts::BitmapFace
    {
        Texture Descriptor{};
        blackout::GPointer<Glyph> TableEnd;
        std::multimap<fonts::GlyphCell, LetterTarget> Letters;
        static std::optional<FontSource> capture(const blackout::ModAPI& api, const Font& font, Texture descriptor, const blackout::GuestGraphicsMemory& memory);
    };
}
