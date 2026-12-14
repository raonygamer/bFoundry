#include <foundry/i18n/Message.hpp>

#include <algorithm>
#include <format>
#include <foundry/text/UTF8.hpp>
#include <vector>

namespace foundry::i18n
{
    namespace
    {
        /// Checks an ASCII language subtag byte.
        ///
        /// @param c Byte to test or convert.
        /// @return True for a letter of either case.
        bool IsAlpha(char c) noexcept
        {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        }

        /// Checks a region code byte.
        ///
        /// @param c Byte to test or convert.
        /// @return True for an ASCII decimal digit.
        bool IsDigit(char c) noexcept
        {
            return c >= '0' && c <= '9';
        }

        /// Normalizes the case of a tag byte.
        ///
        /// @param c Byte to test or convert.
        /// @return Lowercase counterpart or the original byte.
        char Lower(char c) noexcept
        {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        }

        /// Capitalizes a tag byte.
        ///
        /// @param c Byte to test or convert.
        /// @return Uppercase counterpart or the original byte.
        char UpperASCII(char c) noexcept
        {
            return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
        }

        /// Validates a subtag against a character rule.
        ///
        /// @param text Bytes forming the subtag.
        /// @param test Predicate applied to each byte.
        /// @return True if no byte fails the test.
        bool All(std::string_view text, bool (*test)(char) noexcept)
        {
            return std::ranges::all_of(text, test);
        }

        /// Checks a noninitial language subtag byte.
        ///
        /// @param c Byte to test or convert.
        /// @return True for an ASCII letter or digit.
        bool IsAlphanumeric(char c) noexcept
        {
            return IsAlpha(c) || IsDigit(c);
        }

        /// Advances by one UTF-8 code point.
        ///
        /// @param text UTF-8 message.
        /// @param position Offset of an available byte, advanced to the next character.
        /// @return Decoded character or replacement character for a malformed sequence.
        char32_t Decode(std::string_view text, std::size_t& position) noexcept
        {
            std::string_view rest = text.substr(position);
            const char32_t code = text::NextCodePoint(rest);
            position = text.size() - rest.size();
            return code;
        }

        /// Appends one code point as UTF-8.
        ///
        /// @param text Destination string.
        /// @param value Code point to append.
        void Encode(std::string& text, char32_t value)
        {
            if (value < 0x80)
            {
                text += static_cast<char>(value);
            }
            else if (value < 0x800)
            {
                text += static_cast<char>(0xC0 | (value >> 6));
                text += static_cast<char>(0x80 | (value & 0x3F));
            }
            else if (value < 0x10000)
            {
                text += static_cast<char>(0xE0 | (value >> 12));
                text += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
                text += static_cast<char>(0x80 | (value & 0x3F));
            }
            else
            {
                text += static_cast<char>(0xF0 | (value >> 18));
                text += static_cast<char>(0x80 | ((value >> 12) & 0x3F));
                text += static_cast<char>(0x80 | ((value >> 6) & 0x3F));
                text += static_cast<char>(0x80 | (value & 0x3F));
            }
        }

        /// Applies simple Latin case mappings for the supported languages.
        ///
        /// @param c Character requiring at most a one-to-one mapping.
        /// @return Uppercase counterpart or the original code point.
        char32_t UpperLetter(char32_t c) noexcept
        {
            if (c >= U'a' && c <= U'z')
            {
                return c - 32;
            }
            // Latin-1's lowercase letters, but for the division sign.
            if (c >= 0xE0 && c <= 0xFE && c != 0xF7)
            {
                return c - 32;
            }
            if (c == 0xFF)
            {
                return 0x178;
            }
            // Latin Extended-A pairs its letters, the capital first, but for the dotless i
            // and the few that pair the other way.
            if (c >= 0x100 && c <= 0x17F && c != 0x131 && c != 0x138 && c != 0x149 && c != 0x178 && c != 0x17F)
            {
                const bool oddLower = (c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177);
                if (oddLower)
                {
                    return (c & 1) ? c - 1 : c;
                }
                return (c & 1) ? c : c - 1;
            }
            return c;
        }
    }

    std::string Message::FromUTF16(std::u16string_view text)
    {
        std::string result;
        for (std::size_t index = 0; index < text.size(); ++index)
        {
            char32_t point = text[index];
            if (point >= 0xD800 && point <= 0xDFFF)
            {
                if (point < 0xDC00 && index + 1 < text.size() && text[index + 1] >= 0xDC00 && text[index + 1] <= 0xDFFF)
                {
                    point = 0x10000 + ((point - 0xD800) << 10) + (text[++index] - 0xDC00);
                }
                else
                {
                    point = foundry::text::Replacement;
                }
            }
            Encode(result, point);
        }
        return result;
    }

    std::string Message::Canonical(std::string_view tag)
    {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (start <= tag.size())
        {
            const std::size_t end = std::min(tag.find_first_of("-_", start), tag.size());
            parts.emplace_back(tag.substr(start, end - start));
            start = end + 1;
        }
        if (parts.empty() || parts.front().size() < 2 || parts.front().size() > 8 || !All(parts.front(), IsAlpha))
        {
            return {};
        }
        std::string result;
        for (std::size_t index = 0; index < parts.size(); ++index)
        {
            std::string& part = parts[index];
            if (part.empty() || part.size() > 8 || !All(part, IsAlphanumeric))
            {
                return {};
            }
            std::ranges::transform(part, part.begin(), Lower);
            if (index > 0)
            {
                if (part.size() == 4 && All(part, IsAlpha) && index == 1)
                {
                    part[0] = UpperASCII(part[0]);
                }
                else if ((part.size() == 2 && All(part, IsAlpha)) || (part.size() == 3 && All(part, IsDigit)))
                {
                    std::ranges::transform(part, part.begin(), UpperASCII);
                }
                result += '-';
            }
            result += part;
        }
        return result == "und" ? std::string() : result;
    }

    std::optional<std::string> Message::Format(std::string_view pattern, std::span<const MessageArgument> arguments)
    {
        for (std::size_t i = 0; i < arguments.size(); ++i)
        {
            for (std::size_t j = i + 1; j < arguments.size(); ++j)
            {
                if (arguments[i].Name == arguments[j].Name)
                {
                    return std::nullopt;
                }
            }
        }
        std::string result;
        for (std::size_t position = 0; position < pattern.size(); ++position)
        {
            const char c = pattern[position];
            if (c == '\'' && position + 1 < pattern.size() && pattern[position + 1] == '\'')
            {
                result += '\'';
                ++position;
                continue;
            }
            if (c == '}')
            {
                return std::nullopt;
            }
            if (c != '{')
            {
                result += c;
                continue;
            }
            const std::size_t close = pattern.find('}', position);
            if (close == std::string_view::npos)
            {
                return std::nullopt;
            }
            const std::string_view name = pattern.substr(position + 1, close - position - 1);
            const auto argument = std::ranges::find(arguments, name, &MessageArgument::Name);
            if (name.empty() || argument == arguments.end())
            {
                return std::nullopt;
            }
            std::visit([&result](const auto& value)
            {
                if constexpr (std::is_same_v<std::decay_t<decltype(value)>, std::string_view>)
                {
                    result += value;
                }
                else
                {
                    result += std::format("{}", value);
                }
            }, argument->Value);
            position = close;
        }
        return result;
    }

    std::string Message::Upper(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (std::size_t position = 0; position < text.size();)
        {
            const char32_t c = Decode(text, position);
            if (c == 0xDF)
            {
                result += "SS";
                continue;
            }
            Encode(result, UpperLetter(c));
        }
        return result;
    }
}
