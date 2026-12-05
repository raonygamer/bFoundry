#include <blackout/platform/SystemLanguage.hpp>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cstdlib>
#include <string_view>
#endif

namespace blackout::platform
{
#ifdef _WIN32
    std::string systemLanguage()
    {
        wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
        if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), locale, LOCALE_NAME_MAX_LENGTH, 0) == 0)
        {
            return {};
        }
        char tag[LOCALE_NAME_MAX_LENGTH] = {};
        if (WideCharToMultiByte(CP_UTF8, 0, locale, -1, tag, sizeof(tag), nullptr, nullptr) == 0)
        {
            return {};
        }
        return tag;
    }
#else
    std::string systemLanguage()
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
#endif
}
