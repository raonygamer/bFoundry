#pragma once
#include <blackout/I18N.hpp>
#include <optional>
#include <string>

namespace localization
{
    class Message
    {
    public:
        static std::string canonical(const char* tag);
        static std::optional<std::string> format(const std::string& pattern, const std::string& tag, std::span<const blackout::FormatArgument> args);
        static std::string upper(const std::string& text, const std::string& tag);
    };
}
