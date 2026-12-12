#include <foundry/ui/MenuFont.hpp>

#include <foundry/black/Game.hpp>
#include <foundry/text/Utf8.hpp>

#include <bjit/guest/Memory.hpp>

namespace foundry::ui
{
    namespace
    {
        // The next character of UTF-8 text, as a glyph's code holds it: one of the Basic
        // Multilingual Plane, or U+FFFD.
        std::uint16_t nextCharacter(std::string_view& text) noexcept
        {
            const char32_t code = text::nextCodePoint(text);
            return static_cast<std::uint16_t>(code <= 0xFFFF ? code : text::Replacement);
        }
    }

    GPointer<const Font> menuFont() noexcept
    {
        const black::Game* const game = black::Game::get();
        if (!game)
        {
            return nullptr;
        }
        return game->Fonts[1] ? game->Fonts[1] : game->Fonts[0];
    }

    GPointer<const Font> bigFont() noexcept
    {
        const black::Game* const game = black::Game::get();
        return game ? game->Fonts[0] : nullptr;
    }

    float measure(GPointer<const Font> font, std::string_view text) noexcept
    {
        if (!font || !font->Last || text.empty())
        {
            return 0.f;
        }
        GPointer<const black::FontGlyph> glyph = font->glyph(nextCharacter(text));
        float x = -glyph->Left;
        while (!text.empty())
        {
            x += glyph->Advance;
            glyph = font->glyph(nextCharacter(text));
        }
        return font->ScaleX * (x + glyph->Left + glyph->Width * (glyph->Spaced ? font->Spacing : 1.f));
    }
}
