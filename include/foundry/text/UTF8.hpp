#pragma once

#include <cstddef>
#include <string_view>

namespace foundry::text
{
    /// Character used for an unrecognized or incomplete UTF-8 sequence.
    inline constexpr char32_t Replacement = U'�';

    /// Checks the bit prefix of a possible lead byte.
    ///
    /// @param lead First byte of a sequence.
    /// @return Number of following bytes expected, zero for ASCII or an unrecognized prefix.
    constexpr std::size_t TrailingBytes(unsigned char lead) noexcept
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

    /// Consumes one character from a nonempty UTF-8 view. Checks continuation bytes without validating scalar
    /// ranges.
    ///
    /// @param text Nonempty suffix, advanced to the next sequence.
    /// @return Decoded value, or Replacement after consuming only the lead byte for malformed or incomplete
    ///         input.
    constexpr char32_t NextCodePoint(std::string_view& text) noexcept
    {
        const auto lead = static_cast<unsigned char>(text.front());
        text.remove_prefix(1);
        if (lead < 0x80)
        {
            return lead;
        }
        const std::size_t trailing = TrailingBytes(lead);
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
