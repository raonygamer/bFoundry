#pragma once
#include <limits>
#include <string>

namespace blackout
{
    // A module-owned destination in the game's title and pause Options menus.
    // Negative positions precede native entries. General reserves the first position.
    inline constexpr int FirstOptionOrder = (std::numeric_limits<int>::min)();

    struct OptionsEntry
    {
        const char *Title, *Screen;
        int Order;
    };

    inline std::string optionsPagePrefix(const char* page)
    {
        return std::string("menu.options.page.") + page + ".";
    }

    inline constexpr char OptionsEntryPrefix[] = "menu.options.entry.";
}
