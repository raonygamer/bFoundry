#pragma once

#include <blackout/Export.hpp>

#include <blackout/I18N.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace blackout::i18n
{
    using MessageArgument = TextArgument;

    // Language tags and the texts of messages.
    struct BLACKOUT_API Message
    {
        // tag in its canonical form, as BCP 47 writes it: "fr", "en-US", "zh-Hant-TW", with
        // '_' read as '-'; empty where it is no tag, or is "und".
        static std::string canonical(std::string_view tag);

        // pattern with each "{name}" replaced by its argument, and "''" as "'"; none where it
        // names an argument not given, or one twice, or uses more of the message syntax than
        // that, as plural forms.
        static std::optional<std::string> format(std::string_view pattern, std::span<const MessageArgument> arguments);

        // text in capitals, as the menus show it: the Latin letters of the runtime's languages,
        // with "ß" as "SS"; UTF-8 in and out.
        static std::string upper(std::string_view text);
    };
}
