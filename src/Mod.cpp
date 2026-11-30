#include "settings/SettingsMenu.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) && audio::SettingsMenu::publish(*api);
}
