#pragma once

#include <foundry/Export.hpp>

#include <foundry/I18n.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

namespace foundry::i18n
{
    /// Named text or numeric input to message formatting.
    using MessageArgument = TextArgument;

    /// Language tags and the texts of messages.
    struct FOUNDRY_API Message
    {
        /// Converts a wide game caption to the catalog's UTF-8, replacing invalid surrogate pairs.
        ///
        /// @param text UTF-16 code units supplied by a game text field.
        /// @return Caption suitable for display and casing.
        static std::string FromUTF16(std::u16string_view text);

        /// Normalizes case and separators using BCP 47 conventions.
        ///
        /// @param tag Language tag accepting hyphen or underscore separators.
        /// @return Tag such as fr, en-US or zh-Hant-TW, empty for an invalid tag or `und`.
        static std::string Canonical(std::string_view tag);

        /// Expands named placeholders and converts doubled apostrophes to single ones.
        ///
        /// @param pattern Message with placeholders such as `{name}`.
        /// @param arguments Named values, each supplied at most once.
        /// @return Text or no value for malformed braces, duplicate argument names, missing keys or unsupported
        ///         syntax such as plurals.
        static std::optional<std::string> Format(std::string_view pattern, std::span<const MessageArgument> arguments);

        /// Capitalizes Latin menu text, expanding ß to SS.
        ///
        /// @param text UTF-8 caption.
        /// @return Capitalized UTF-8 text.
        static std::string Upper(std::string_view text);
    };
}
