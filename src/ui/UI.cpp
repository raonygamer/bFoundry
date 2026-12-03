#include "UI.hpp"
#include "animation/MenuAnimation.hpp"
#include "animation/MovieInterpolation.hpp"
#include "flash/FlashService.hpp"
#include "flash/MenuFont.hpp"
#include "flash/MovieBindings.hpp"
#include "flash/MovieMembers.hpp"
#include "flash/MoviePlayback.hpp"
#include "flash/StageGeometry.hpp"
#include "hud/HUDPanels.hpp"
#include "menu/ControlSetup.hpp"
#include "menu/FullscreenScenes.hpp"
#include "menu/MenuControls.hpp"
#include "menu/MoviePages.hpp"
#include "menu/OptionScenes.hpp"
#include "menu/ProgressBars.hpp"
#include "menu/RootOptions.hpp"
#include "menu/SetupValues.hpp"
#include "menu/SharedCategories.hpp"
#include <blackout/MenuSurface.hpp>

bool ui::UI::start(const blackout::ModAPI& api)
{
    return ui::FlashService::instance().publish(api) && api.publishService(blackout::MenuFontService, &MenuFont::service()) && api.publishService(blackout::NativeStageService, &StageGeometry::service()) && ui::MenuControls::publish(api) && ui::HUDPanels::publish(api) && MoviePlayback::start(api) && MoviePages::start(api) && ui::MovieInterpolation::publish(api) && ui::MenuAnimation::publish(api) && ui::OptionScenes::publish(api) && ui::FullscreenScenes::publish(api) && ui::SharedCategories::publish(api) && ui::ProgressBars::publish(api) && ui::SetupValues::publish(api) && ui::ControlSetup::publish(api) && ui::RootOptions::publish(api);
}

void ui::UI::stop()
{
    ui::FullscreenScenes::release();
    ui::OptionScenes::release();
    ui::FlashService::instance().release();
    MovieMembers::release();
    MovieBindings::script().release();
    StageGeometry::release();
}
