#include <foundry/platform/SystemLanguage.hpp>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace foundry::platform
{
    std::string GetSystemLanguage()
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
}
