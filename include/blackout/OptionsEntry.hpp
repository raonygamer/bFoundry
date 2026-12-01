#pragma once
#include <string>
namespace blackout
{
    // A module-owned destination in the game's title and pause Options menus.
    struct OptionsEntry
    {
        const char *Title, *Screen;
        int Order;
    };
    inline std::string OptionsPagePrefix(const char* page)
    {
        return std::string("menu.options.page.") + page + ".";
    }
    inline constexpr char OptionsEntryPrefix[] = "menu.options.entry.";
}
