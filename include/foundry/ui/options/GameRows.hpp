#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/options/OptionCatalog.hpp>

#include <string>

namespace foundry::ui::options
{
    // Rows of the game's own settings, as its options pages' scripts change them: each read
    // from its extern variable and changed through its native, through the runtime's page
    // scripts (PageScripts). A row is greyed out while no page group has its native, as
    // where the game's pages that set it are not loaded. Labels may be the game's strings,
    // as "$FE_INVERTLOOK".

    // On or off: the variable is 1 for on; the native takes 1 or 0, as the pause menu's
    // BkValueList calls its move function (PauseMenuOptionXbox's ToggleInvertLook).
    FOUNDRY_API OptionRow gameToggle(std::string label, std::string variable, std::string native);

    // A volume from 0 to 100 in tenths, as the pause menu's BkMovieclipSlider, from 0 to 100
    // over its bullets' eleven frames; the native takes the new value (SetSfxValue).
    FOUNDRY_API OptionRow gameVolume(std::string label, std::string variable, std::string native);
}
