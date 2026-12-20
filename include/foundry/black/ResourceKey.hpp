#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

/// @file
/// The 64-bit keys BLACK names its resources by, its weapons and its movies' geometry among them (USA
/// default.xbe).

namespace black
{
    /// A name as the game keys it: its first Length characters as base-40 digits, the first the most significant,
    /// and the positions past its end as zero digits, as the encoder at 0xC0C00 codes them.
    struct ResourceKey
    {
        static constexpr std::size_t Length = 12;        ///< Characters a key holds; the encoder reads no further.
        static constexpr std::uint64_t Base = 40;        ///< Radix of the digits.
        static constexpr std::uint64_t FirstDigit = 3;   ///< Digit of the character zero.
        static constexpr std::uint64_t FirstLetter = 13; ///< Digit of the letter A, in either case.

        /// @param character A character of a name.
        /// @return Its digit: space 0, "-" 1, "/" 2, digits from FirstDigit, letters from FirstLetter in either
        ///         case, "_" 39; none for a character the game's names do not use.
        /// @note The encoder codes any other character too, as a neighbouring range's digit or as zero.
        static constexpr std::optional<std::uint64_t> Digit(char character) noexcept
        {
            if (character >= '0' && character <= '9')
            {
                return FirstDigit + static_cast<std::uint64_t>(character - '0');
            }
            if (character >= 'A' && character <= 'Z')
            {
                return FirstLetter + static_cast<std::uint64_t>(character - 'A');
            }
            if (character >= 'a' && character <= 'z')
            {
                return FirstLetter + static_cast<std::uint64_t>(character - 'a');
            }
            switch (character)
            {
            case ' ':
                return 0;
            case '-':
                return 1;
            case '/':
                return 2;
            case '_':
                return Base - 1;
            default:
                return std::nullopt;
            }
        }

        /// Codes a name as the game's key for it.
        ///
        /// @param name Up to Length characters, each with a Digit.
        /// @return The key, or none for a longer name or a character without a digit.
        static constexpr std::optional<std::uint64_t> Encode(std::string_view name) noexcept
        {
            if (name.size() > Length)
            {
                return std::nullopt;
            }
            std::uint64_t key = 0;
            for (std::size_t position = 0; position < Length; ++position)
            {
                key *= Base;
                if (position < name.size())
                {
                    const std::optional<std::uint64_t> digit = Digit(name[position]);
                    if (!digit)
                    {
                        return std::nullopt;
                    }
                    key += *digit;
                }
            }
            return key;
        }

        /// Spells a key's name, its letters in capitals.
        ///
        /// @param key A key the game's encoder made.
        /// @return The name without the positions past its end, empty for zero. Encode gives the key back.
        static constexpr std::string Decode(std::uint64_t key)
        {
            constexpr std::string_view Digits = " -/0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_";
            static_assert(Digits.size() == Base);
            std::string name(Length, ' ');
            for (std::size_t position = Length; position > 0; --position)
            {
                name[position - 1] = Digits[key % Base];
                key /= Base;
            }
            name.resize(name.find_last_not_of(' ') + 1);
            return name;
        }
    };

    // The sniper rifle's name, which the shots' impact compares its weapon's with at 0x1DB86C.
    static_assert(ResourceKey::Encode("BG1_SNR") == 0x54461524B8230000ull && ResourceKey::Encode("bg1_snr") == ResourceKey::Encode("BG1_SNR"));
    static_assert(ResourceKey::Decode(0x54461524B8230000ull) == "BG1_SNR" && ResourceKey::Decode(0).empty());
}
