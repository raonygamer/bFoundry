#include "MenuFont.hpp"
#include "core/game/GameFonts.hpp"
#include <algorithm>
#include <blackout/MenuFont.hpp>
#include <string_view>
#include <unicode/utf8.h>

namespace ui
{
    namespace
    {
        struct Stage
        {
            static constexpr blackout::GPointer<const float> HorizontalInset{ 0x295DA4 };
        };

        std::uint16_t nextCharacter(std::string_view& text)
        {
            // A retail glyph key holds one BMP code point.
            const auto* bytes = reinterpret_cast<const std::uint8_t*>(text.data());
            int index = 0;
            UChar32 code;
            U8_NEXT_OR_FFFD(bytes, index, static_cast<int>(std::min<std::size_t>(text.size(), 4)), code);
            text.remove_prefix(index);
            return static_cast<std::uint16_t>(code <= 0xffff ? code : 0xfffd);
        }
    }

    float MenuFont::measure(std::uint32_t address, const char* text)
    {
        blackout::GPointer<const retail::Font> font(address);
        if (!font || !font->Last || !text || !*text)
            return 0;
        std::string_view remaining(text);
        const auto* glyph = font->glyph(nextCharacter(remaining));
        float x = -glyph->Left;
        while (!remaining.empty())
        {
            x += glyph->Advance;
            glyph = font->glyph(nextCharacter(remaining));
        }
        return font->ScaleX * (x + glyph->Left + glyph->Width * (glyph->Spaced ? font->Spacing : 1.f));
    }

    const blackout::MenuFont& MenuFont::service()
    {
        static constexpr blackout::MenuFont s_Service{ [](X86Context&)
        {
            auto game = *retail::GameFonts::Current;
            return game ? game->menuFont().address() : 0u;
        }, measure, []
        {
            return *Stage::HorizontalInset;
        } };
        return s_Service;
    }
}
