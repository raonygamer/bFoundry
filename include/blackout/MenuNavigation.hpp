#pragma once

namespace blackout
{
    // Attach a registered screen to a retail button's pending actionSelectPage transition.
    struct MenuNavigation
    {
        bool (*Follow)(const char* screenService, const char* parentPage);
        bool follow(const char* screenService, const char* parentPage) const
        {
            return Follow(screenService, parentPage);
        }
    };
    inline constexpr char MenuNavigationService[] = "menu.navigation.1";
}
