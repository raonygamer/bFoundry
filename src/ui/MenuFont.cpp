#include <foundry/ui/MenuFont.hpp>

#include <foundry/fixes/WorldLayout.hpp>

#include <bjit/Memory.hpp>

namespace foundry::ui
{
    namespace
    {
        // The next character of UTF-8 text, as a glyph's code holds it: one of the Basic
        // Multilingual Plane, or U+FFFD.
        std::uint16_t nextCharacter(std::string_view& text) noexcept
        {
            constexpr std::uint16_t Replacement = 0xFFFD;
            const auto lead = static_cast<std::uint8_t>(text.front());
            text.remove_prefix(1);
            const std::size_t trailing = lead < 0x80 ? 0 : (lead & 0xE0) == 0xC0 ? 1
                                                       : (lead & 0xF0) == 0xE0   ? 2
                                                       : (lead & 0xF8) == 0xF0   ? 3
                                                                                 : 4;
            if (trailing == 0)
            {
                return lead;
            }
            if (trailing > 3 || text.size() < trailing)
            {
                return Replacement;
            }
            std::uint32_t code = lead & (0x3Fu >> trailing);
            for (std::size_t index = 0; index < trailing; ++index)
            {
                const auto next = static_cast<std::uint8_t>(text.front());
                if ((next & 0xC0) != 0x80)
                {
                    return Replacement;
                }
                code = code << 6 | (next & 0x3Fu);
                text.remove_prefix(1);
            }
            return code <= 0xFFFF ? static_cast<std::uint16_t>(code) : Replacement;
        }
    }

    GPointer<const Glyph> Font::glyph(std::uint16_t code) const noexcept
    {
        constexpr std::uint32_t MostInBucket = 1024;
        GPointer<const Glyph> entry = Buckets[code & 0x7F];
        for (std::uint32_t count = 0; entry && entry < Last && count < MostInBucket && (entry->Code & 0x7F) == (code & 0x7F); ++count, entry = entry + 1)
        {
            if (entry->Code == code)
            {
                return entry;
            }
        }
        return Last;
    }

    GPointer<const Font> menuFont() noexcept
    {
        const fixes::layout::Game* const game = fixes::layout::Game::get();
        if (!game)
        {
            return nullptr;
        }
        return game->Fonts[1] ? game->Fonts[1] : game->Fonts[0];
    }

    GPointer<const Font> bigFont() noexcept
    {
        const fixes::layout::Game* const game = fixes::layout::Game::get();
        return game ? game->Fonts[0] : nullptr;
    }

    float measure(GPointer<const Font> font, std::string_view text) noexcept
    {
        if (!font || !font->Last || text.empty())
        {
            return 0.f;
        }
        GPointer<const Glyph> glyph = font->glyph(nextCharacter(text));
        float x = -glyph->Left;
        while (!text.empty())
        {
            x += glyph->Advance;
            glyph = font->glyph(nextCharacter(text));
        }
        return font->ScaleX * (x + glyph->Left + glyph->Width * (glyph->Spaced ? font->Spacing : 1.f));
    }
}
