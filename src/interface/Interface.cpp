#include "Interface.hpp"
#include "artwork/InlineRenderer.hpp"
#include "artwork/MenuCursor.hpp"
#include "focus/FocusPause.hpp"
#include "frontend/ColourFilter.hpp"
#include "frontend/Frontend.hpp"
#include "frontend/MenuOverlay.hpp"
#include "hud/ControlHUD.hpp"
#include "hud/ControlSurface.hpp"
#include "hud/HUDGeometry.hpp"
#include "hud/HUDLayers.hpp"
#include "hud/HUDPlacement.hpp"
#include "menu/TitleMenu.hpp"
#include "profile/ProfileMessages.hpp"
#include "prompts/ButtonPrompts.hpp"
#include "prompts/ControllerArtwork.hpp"
#include "prompts/InlinePrompts.hpp"
#include "prompts/MenuArtwork.hpp"
#include "prompts/MenuLegends.hpp"
#include "prompts/PromptWording.hpp"
#include "settings/SettingsMenu.hpp"
#include <blackout/ModAPI.hpp>

bool presentation::Interface::start(const blackout::ModAPI& api)
{

    if (!MenuCursor::start(api) || !presentation::SettingsMenu::publish(api))
        return false;
    if (!ProfileMessages::start(api) || !presentation::TitleMenu::publish(api))
        return false;
    if (!presentation::ControllerArtwork::publish(api) || !presentation::ButtonPrompts::publish(api, api.Directory) || !InlinePrompts::start(api) || !MenuLegends::start(api) || !PromptWording::start(api))
        return false;
    if (!HUDPlacement::start(api) || !HUDGeometry::start(api) || !InlineRenderer::start(api))
        return false;
    if (!ControlSurface::publish(api) || !HUDLayers::start(api) || !presentation::ControlHUD::publish(api, api.Directory))
        return false;
    if (!presentation::ColourFilter::publish(api))
        return false;
    if (!presentation::MenuOverlay::publish(api))
        return false;
    if (!presentation::Frontend::publish(api, api.Directory))
        return false;
    return presentation::FocusPause::start(api);
}

void presentation::Interface::stop()
{
    MenuCursor::stop();
    FocusPause::stop();
    ControlSurface::stop();
    HUDLayers::stop();
    InlineRenderer::stop();
    HUDPlacement::stop();
    InlinePrompts::stop();
    PromptAtlas::instance().stop();
    MenuArtwork::stop();
    PromptWording::stop();
    presentation::Frontend::release();
    presentation::MenuOverlay::release();
    presentation::TitleMenu::release();
}
