#include <blackout/i18n/Message.hpp>

#include <algorithm>
#include <format>
#include <vector>

namespace blackout::i18n
{
    namespace
    {
        bool alpha(char c) noexcept
        {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        }

        bool digit(char c) noexcept
        {
            return c >= '0' && c <= '9';
        }

        char lower(char c) noexcept
        {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
        }

        char upperASCII(char c) noexcept
        {
            return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
        }

        bool all(std::string_view text, bool (*test)(char) noexcept)
        {
            return std::ranges::all_of(text, test);
        }

        bool alphanumeric(char c) noexcept
        {
            return alpha(c) || digit(c);
        }

        // One code point of text at position, which it moves past; U+FFFD where the bytes are
        // not UTF-8.
        char32_t decode(std::string_view text, std::size_t& position) noexcept
        {
            const auto lead = static_cast<unsigned char>(text[position++]);
            if (lead < 0x80)
            {
                return lead;
            }
            const std::size_t count = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2
                                                     : lead >= 0xC0   ? 1
                                                                      : 0;
            if (count == 0 || position + count > text.size())
            {
                return U'�';
            }
            char32_t value = lead & (0x3F >> count);
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto next = static_cast<unsigned char>(text[position]);
                if ((next & 0xC0) != 0x80)
                {
                    return U'�';
                }
                value = (value << 6) | (next & 0x3F);
                ++position;
            }
            return value;
        }

        void encode(std::string& text, char32_t value)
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

        char32_t upperLetter(char32_t c) noexcept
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

    std::string Message::canonical(std::string_view tag)
    {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (start <= tag.size())
        {
            const std::size_t end = std::min(tag.find_first_of("-_", start), tag.size());
            parts.emplace_back(tag.substr(start, end - start));
            start = end + 1;
        }
        if (parts.empty() || parts.front().size() < 2 || parts.front().size() > 8 || !all(parts.front(), alpha))
        {
            return {};
        }
        std::string result;
        for (std::size_t index = 0; index < parts.size(); ++index)
        {
            std::string& part = parts[index];
            if (part.empty() || part.size() > 8 || !all(part, alphanumeric))
            {
                return {};
            }
            std::ranges::transform(part, part.begin(), lower);
            if (index > 0)
            {
                if (part.size() == 4 && all(part, alpha) && index == 1)
                {
                    part[0] = upperASCII(part[0]);
                }
                else if ((part.size() == 2 && all(part, alpha)) || (part.size() == 3 && all(part, digit)))
                {
                    std::ranges::transform(part, part.begin(), upperASCII);
                }
                result += '-';
            }
            result += part;
        }
        return result == "und" ? std::string() : result;
    }

    std::optional<std::string> Message::format(std::string_view pattern, std::span<const MessageArgument> arguments)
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

    std::string Message::upper(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        for (std::size_t position = 0; position < text.size();)
        {
            const char32_t c = decode(text, position);
            if (c == 0xDF)
            {
                result += "SS";
                continue;
            }
            encode(result, upperLetter(c));
        }
        return result;
    }
}
