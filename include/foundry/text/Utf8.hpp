#pragma once

#include <cstddef>
#include <string_view>

namespace foundry::text
{
    // What a character that is not UTF-8 reads as.
    inline constexpr char32_t Replacement = U'�';

    // The bytes after a UTF-8 lead byte, or none where it cannot lead: 0 for ASCII too.
    constexpr std::size_t trailingBytes(unsigned char lead) noexcept
    {
        if ((lead & 0xE0) == 0xC0)
        {
            return 1;
        }
        if ((lead & 0xF0) == 0xE0)
        {
            return 2;
        }
        if ((lead & 0xF8) == 0xF0)
        {
            return 3;
        }
        return 0;
    }

    // The next code point of UTF-8 text, which it moves past: Replacement, past the lead
    // byte alone, where the bytes are not UTF-8. text is not empty.
    constexpr char32_t nextCodePoint(std::string_view& text) noexcept
    {
        const auto lead = static_cast<unsigned char>(text.front());
        text.remove_prefix(1);
        if (lead < 0x80)
        {
            return lead;
        }
        const std::size_t trailing = trailingBytes(lead);
        if (trailing == 0 || text.size() < trailing)
        {
            return Replacement;
        }
        char32_t code = lead & (0x3Fu >> trailing);
        for (std::size_t index = 0; index < trailing; ++index)
        {
            const auto next = static_cast<unsigned char>(text[index]);
            if ((next & 0xC0) != 0x80)
            {
                return Replacement;
            }
            code = code << 6 | (next & 0x3Fu);
        }
        text.remove_prefix(trailing);
        return code;
    }
}
