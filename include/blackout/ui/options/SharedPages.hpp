#pragma once

#include <cstdint>
#include <limits>
#include <string_view>

// The options pages the runtime's features share with each other and with mods, by the ids
// OptionCatalog::page takes: the menus' entries, and the pages under PICTURE SETUP.
namespace blackout::ui::options::pages
{
    struct SharedPage
    {
        std::string_view ID;
        // Its entry's label, or its link's under its parent.
        std::string_view Title;
        // Its entry's order, or its link's among its parent's rows.
        std::int32_t Order;
    };

    // The first entry, ahead of the game's own.
    inline constexpr SharedPage General = { "general", "blackout-i18n/general", std::numeric_limits<std::int32_t>::min() };
    inline constexpr SharedPage Interface = { "interface", "INTERFACE", 4 };
    // TEXT, under INTERFACE: the scalable fonts.
    inline constexpr SharedPage Text = { "text", "blackout-truetype/text", 3 };
    // ICONS, under INTERFACE: the prompts' artwork.
    inline constexpr SharedPage Icons = { "icons", "blackout-interface/icons", 4 };
    // SOUND SETUP: the title menu's own page shows it after its rows; the pause menu lists
    // it, with the game's volumes taken from its page.
    inline constexpr SharedPage Sound = { "sound", "blackout-audio/sound_setup", 1 };

    // PICTURE SETUP: the display's own rows, with MONITOR, CAMERA and GRAPHICS under it.
    inline constexpr SharedPage Display = { "display", "blackout-display/picture_setup", 0 };
    inline constexpr SharedPage Monitor = { "monitor", "blackout-display/monitor", 0 };
    inline constexpr SharedPage Camera = { "camera", "blackout-display/camera", 1 };
    // Filled by mods, such as ray tracing; it shows once one adds a row.
    inline constexpr SharedPage Graphics = { "graphics", "GRAPHICS", 2 };

    // A tab for each mod that has settings, as OptionCatalog::modTab adds them; listed
    // without any, below the game's own entries.
    inline constexpr SharedPage ModSettings = { "mod-settings", "MOD SETTINGS", 900 };
    // The installed mods, a full-screen scene in place of rows.
    inline constexpr SharedPage Mods = { "mods", "MODS", 1000 };
}
