#pragma once

#include <cstdint>
#include <limits>
#include <string_view>

/// Shared OptionCatalog page IDs, labels and priorities for runtime features and mods.
namespace foundry::ui::options::pages
{
    /// Defaults for registering a menu entry or linking it under another page.
    struct SharedPage
    {
        std::string_view ID; ///< Stable key passed to OptionCatalog::Page.
        /// Its entry's label, or its link's under its parent.
        std::string_view Title;
        /// Its entry's order, or its link's among its parent's rows.
        std::int32_t Order;
    };

    /// The first entry, ahead of the game's own.
    inline constexpr SharedPage General = { "general", "foundry-i18n/general", std::numeric_limits<std::int32_t>::min() };
    /// Control setup and device bindings.
    inline constexpr SharedPage Input = { "foundry-input.control_setup", "foundry-input/control_setup", 0 };
    /// Original front-end profile and storage operations.
    inline constexpr SharedPage Profile = { "profile", "$FE_PLAYERPROFILE", 3 };
    /// Options for fonts and prompt artwork.
    inline constexpr SharedPage Interface = { "interface", "INTERFACE", 4 };
    /// Campaign and weapon settings contributed by mods.
    inline constexpr SharedPage Gameplay = { "gameplay", "GAMEPLAY", 5 };
    /// Scalable font options under INTERFACE.
    inline constexpr SharedPage Text = { "text", "foundry-truetype/text", 3 };
    /// Prompt artwork options under INTERFACE.
    inline constexpr SharedPage Icons = { "icons", "foundry-interface/icons", 4 };
    /// SOUND SETUP follows the title menu's own rows. The pause menu lists it with volume settings from the game
    /// page.
    inline constexpr SharedPage Sound = { "sound", "foundry-audio/sound_setup", 1 };

    /// Per-category gains under AUDIO.
    inline constexpr SharedPage Mixer = { "sound.mixer", "foundry-audio/mixer", 0 };

    /// PICTURE SETUP holds display options and the MONITOR, CAMERA and GRAPHICS links.
    inline constexpr SharedPage Display = { "display", "foundry-display/picture_setup", 2 };
    /// Monitor selection under PICTURE SETUP.
    inline constexpr SharedPage Monitor = { "monitor", "foundry-display/monitor", 0 };
    /// Camera controls under PICTURE SETUP.
    inline constexpr SharedPage Camera = { "camera", "foundry-display/camera", 1 };
    /// Graphics options such as ray tracing, visible once a mod adds a row.
    inline constexpr SharedPage Graphics = { "graphics", "foundry-display/graphics", 2 };

    /// Persistent MOD SETTINGS entry below the built-in options, with tabs contributed through
    /// OptionCatalog::ModTab.
    inline constexpr SharedPage ModSettings = { "mod-settings", "MOD SETTINGS", 900 };
    /// The installed mods, a full-screen scene in place of rows.
    inline constexpr SharedPage Mods = { "mods", "MODS", 1000 };
}
