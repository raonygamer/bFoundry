#include "movie/MoviePlayback.hpp"
#include "settings/SettingsMenu.hpp"
#include <blackout/LocalizationAssets.hpp>

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory)
{
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) && blackout::LocalizationAssets::publish(*api, "assets/translations/menu.json") && cinematics::SettingsMenu::publish(*api) &&
           cinematics::MoviePlayback::instance().load(*api, directory);
}

BLACKOUT_EXPORT void BlackoutUnload()
{
    cinematics::MoviePlayback::instance().unload();
}
