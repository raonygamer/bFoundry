#include "animation/MenuAnimation.hpp"
#include "animation/MovieInterpolation.hpp"
#include "flash/FlashService.hpp"
#include "hud/HUDPanels.hpp"
#include "menu/ControlSetup.hpp"
#include "menu/FullscreenScenes.hpp"
#include "menu/MenuControls.hpp"
#include "menu/OptionScenes.hpp"
#include "menu/RootOptions.hpp"
#include "menu/SetupValues.hpp"
#include "menu/SharedCategories.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) &&
           ui::FlashService::instance().publish(*api) && ui::MenuControls::publish(*api) && ui::HUDPanels::publish(*api) && ui::MovieInterpolation::publish(*api) && ui::MenuAnimation::publish(*api) && ui::OptionScenes::publish(*api) && ui::FullscreenScenes::publish(*api) && ui::SharedCategories::publish(*api) && ui::SetupValues::publish(*api) && ui::ControlSetup::publish(*api) && ui::RootOptions::publish(*api);
}

BLACKOUT_EXPORT void BlackoutUnload()
{
    ui::FullscreenScenes::release();
    ui::OptionScenes::release();
    ui::FlashService::instance().release();
}
