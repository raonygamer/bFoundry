#pragma once
#include <blackout/OptionsEntry.hpp>

namespace blackout
{
    struct SetupCategory
    {
        const char *Screen, *Title;
    };

    inline constexpr char PictureSetupCategory[] = "blackout-ui.setup.picture.category.1";
    // An OptionScreen providing additional rows inside a retail setup page.
    inline constexpr char ControlSetupOptions[] = "blackout-ui.setup.control.rows.1";
    inline constexpr char SoundSetupOptions[] = "blackout-ui.setup.sound.rows.1";
}
