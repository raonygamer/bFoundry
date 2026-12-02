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
    struct FontSource : fonts::BitmapFace
    {
        Texture Descriptor{};
        blackout::GPointer<Glyph> TableEnd;
        std::multimap<fonts::GlyphCell, LetterTarget> Letters;
        void decodePixels();
        static std::optional<FontSource> capture(const blackout::ModAPI& api, const Font& font, Texture descriptor, const blackout::GuestGraphicsMemory& memory);

    private:
        std::vector<std::uint8_t> m_Blocks;
    };
}
