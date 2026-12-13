#include <foundry/platform/SystemLanguage.hpp>

#include <cstdlib>
#include <string_view>

namespace foundry::platform
{
    std::string GetSystemLanguage()
    {
        // As gettext reads them: LANGUAGE's first choice, unless the locale is C, then the
        // locale for messages.
        std::string_view locale;
        for (const char* name : { "LC_ALL", "LC_MESSAGES", "LANG" })
        {
            const char* value = std::getenv(name);
            if (value && *value)
            {
                locale = value;
                break;
            }
        }
        if (locale.empty() || locale == "C" || locale == "POSIX" || locale.starts_with("C."))
        {
            return {};
        }
        if (const char* choices = std::getenv("LANGUAGE"); choices && *choices)
        {
            const std::string_view list(choices);
            locale = list.substr(0, list.find(':'));
        }
        // "fr_FR.UTF-8@euro" is fr_FR.
        return std::string(locale.substr(0, locale.find_first_of(".@")));
    }
}
