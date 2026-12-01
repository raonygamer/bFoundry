#include "controls/Bindings.hpp"
#include "controls/MovieInput.hpp"
#include "dualsense/AdaptiveTriggers.hpp"
#include "keyboard/KeyboardMapping.hpp"
#include "settings/InputMenus.hpp"
#include "settings/SettingsMenu.hpp"
#include <blackout/LocalizationAssets.hpp>
#include <blackout/ModAPI.hpp>

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api))
        return false;
    if (!blackout::LocalizationAssets::publish(*api, "assets/translations/menu.json"))
        return false;
    if (!input::Bindings::publish(*api))
        return false;
    if (!input::SettingsMenu::publish(*api))
        return false;
    if (!input::KeyboardMapping::publish(*api))
        return false;
    if (!input::InputMenus::publish(*api))
        return false;
    if (!input::MovieInput::publish(*api))
        return false;
    if (!input::AdaptiveTriggers::publish(*api))
        return false;
    return true;
}

BLACKOUT_EXPORT void BlackoutUnload()
{
    input::AdaptiveTriggers::release();
}
