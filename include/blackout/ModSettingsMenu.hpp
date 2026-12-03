#pragma once
#include <blackout/ServiceRef.hpp>
#include <blackout/SharedOptions.hpp>

namespace blackout
{
    // The MOD SETTINGS tab of the Options menu, where each mod keeps a tab of its own. Acquire it and add one:
    //     static constexpr SharedOptions s_Tab{ "example", "EXAMPLE", 0, s_Rows, std::size(s_Rows) };
    //     ServiceRef<ModSettingsMenu> menu(*api, ModSettingsMenuService);
    //     return menu && menu->addTab(*api, s_Tab);
    // Rows work as on any SharedOptions page, with the tab's title as their group. A tab may have none yet: choosing
    // it plays the game's error sound. ModSettingsPage does all of this for rows saved in preferences.json.
    struct ModSettingsMenu
    {
        bool (*AddTab)(const ModAPI* owner, const SharedOptions* tab);
        static constexpr char TabPrefix[] = "blackout-ui.mod-settings.tab.";

        // the tab and its rows need static storage; Order sorts tabs, then their IDs
        bool addTab(const ModAPI& owner, const SharedOptions& tab) const
        {
            return AddTab(&owner, &tab);
        }
    };

    inline constexpr char ModSettingsMenuService[] = "blackout-ui.mod-settings.1";
}
