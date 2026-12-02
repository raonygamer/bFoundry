#include "Message.hpp"
#include <algorithm>
#include <unicode/locid.h>
#include <unicode/messagepattern.h>
#include <unicode/msgfmt.h>
#include <vector>

namespace localization
{
    std::string Message::canonical(const char* tag)
    {
        if (!tag || !*tag)
            return {};
        UErrorCode status = U_ZERO_ERROR;
        const auto locale = icu::Locale::forLanguageTag(tag, status);
        const auto result = locale.toLanguageTag<std::string>(status);
        return U_SUCCESS(status) && result != "und" ? result : std::string{};
    }

    std::optional<std::string> Message::format(const std::string& pattern, const std::string& tag, std::span<const blackout::FormatArgument> args)
    {
        UErrorCode status = U_ZERO_ERROR;
        const auto locale = icu::Locale::forLanguageTag(tag, status);
        icu::MessageFormat formatter(icu::UnicodeString::fromUTF8(pattern), locale, status);
        std::vector<icu::UnicodeString> names;
        std::vector<icu::Formattable> values;
        for (const auto& arg : args)
        {
            if (!arg.Name)
                return {};
            names.emplace_back(icu::UnicodeString::fromUTF8(arg.Name));
            switch (arg.Type)
            {
            case blackout::ArgumentType::Text:
                if (!arg.Text)
                    return {};
                values.emplace_back(icu::UnicodeString::fromUTF8(arg.Text));
                break;
            case blackout::ArgumentType::Integer:
                values.emplace_back(arg.Integer);
                break;
            case blackout::ArgumentType::Decimal:
                values.emplace_back(arg.Decimal);
                break;
            default:
                return {};
            }
        }
        const icu::MessagePattern parsed(icu::UnicodeString::fromUTF8(pattern), nullptr, status);
        for (int32_t i = 0; U_SUCCESS(status) && i < parsed.countParts(); ++i)
        {
            const auto type = parsed.getPartType(i);
            if (type != UMSGPAT_PART_TYPE_ARG_NAME && type != UMSGPAT_PART_TYPE_ARG_NUMBER)
                continue;
            const auto name = parsed.getSubstring(parsed.getPart(i));
            if (std::ranges::count(names, name) != 1)
                return {};
        }
        icu::UnicodeString output;
        formatter.format(names.data(), values.data(), static_cast<int32_t>(values.size()), output, status);
        if (U_FAILURE(status))
            return {};
        std::string result;
        return output.toUTF8String(result);
    }

    std::string Message::upper(const std::string& text, const std::string& tag)
    {
        UErrorCode status = U_ZERO_ERROR;
        auto value = icu::UnicodeString::fromUTF8(text);
        value.toUpper(icu::Locale::forLanguageTag(tag, status));
        std::string result;
        return value.toUTF8String(result);
    }
}
