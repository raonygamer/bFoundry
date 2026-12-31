#include <foundry/ui/MenuFont.hpp>

#include <foundry/black/Game.hpp>
#include <foundry/text/UTF8.hpp>

#include <bjit/guest/Memory.hpp>

namespace foundry::ui
{
    namespace
    {
        /// Consumes one UTF-8 character for the game's 16-bit glyph lookup.
        ///
        /// @param text Remaining input, advanced past the character.
        /// @return Code in the Basic Multilingual Plane, or U+FFFD for a malformed or supplementary character.
        std::uint16_t NextCharacter(std::string_view& text) noexcept
        {
            const char32_t code = text::NextCodePoint(text);
            return static_cast<std::uint16_t>(code <= 0xFFFF ? code : text::Replacement);
        }

        /// @return The game, or null before creation and in a release whose game is not known.
        const black::Game* FindGame() noexcept
        {
            return black::Game::Current ? black::Game::Get() : nullptr;
        }
    }

    GPointer<const Font> GetMenuFont() noexcept
    {
        const black::Game* const game = FindGame();
        if (!game)
        {
            return nullptr;
        }
        return game->Fonts[1] ? game->Fonts[1] : game->Fonts[0];
    }

    GPointer<const Font> GetBigFont() noexcept
    {
        const black::Game* const game = FindGame();
        return game ? game->Fonts[0] : nullptr;
    }

    float Measure(GPointer<const Font> font, std::string_view text) noexcept
    {
        if (!font || !font->Last || text.empty())
        {
            return 0.f;
        }
        GPointer<const black::FontGlyph> glyph = font->Glyph(NextCharacter(text));
        float x = -glyph->Left;
        while (!text.empty())
        {
            x += glyph->Advance;
            glyph = font->Glyph(NextCharacter(text));
        }
        return font->ScaleX * (x + glyph->Left + glyph->Width * (glyph->Spaced ? font->Spacing : 1.f));
    }
}
