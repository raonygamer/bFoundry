#include "settings/SettingsMenu.hpp"
#include <blackout/LocalizationAssets.hpp>

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) && blackout::LocalizationAssets::publish(*api, "assets/translations/menu.json") && audio::SettingsMenu::publish(*api);
}
