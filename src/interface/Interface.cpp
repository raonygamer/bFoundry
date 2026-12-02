#include "Interface.hpp"
#include "focusaudio/FocusAudio.hpp"
#include "frontend/ColourFilter.hpp"
#include "frontend/Frontend.hpp"
#include "frontend/MenuOverlay.hpp"
#include "hud/ControlHUD.hpp"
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

    if (!presentation::SettingsMenu::publish(api))
        return false;
    if (!ProfileMessages::start(api) || !presentation::TitleMenu::publish(api))
        return false;
    if (!presentation::ControllerArtwork::publish(api) || !presentation::ButtonPrompts::publish(api, api.Directory) || !InlinePrompts::start(api) || !MenuLegends::publish(api) || !PromptWording::start(api))
        return false;
    if (!presentation::ControlHUD::publish(api, api.Directory))
        return false;
    if (!presentation::ColourFilter::publish(api))
        return false;
    if (!presentation::MenuOverlay::publish(api))
        return false;
    if (!presentation::Frontend::publish(api, api.Directory))
        return false;
    return presentation::FocusAudio::publish(api, api.Directory);
}

void presentation::Interface::stop()
{
    InlinePrompts::stop();
    MenuArtwork::stop();
    PromptWording::stop();
    presentation::Frontend::release();
    presentation::MenuOverlay::release();
    presentation::TitleMenu::release();
}
