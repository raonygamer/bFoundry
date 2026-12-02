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
#include "prompts/MenuLegends.hpp"
#include "prompts/MenuArtwork.hpp"
#include "prompts/PromptWording.hpp"
#include "settings/SettingsMenu.hpp"
#include "subtitles/CaptionRenderer.hpp"
#include "subtitles/SubtitlePlayback.hpp"
#include <blackout/ModAPI.hpp>

bool presentation::Interface::start(const blackout::ModAPI& api)
{

    if (!presentation::SettingsMenu::publish(api))
        return false;
    if (!ProfileMessages::start(api) || !presentation::TitleMenu::publish(api))
        return false;
    if (!presentation::ControllerArtwork::publish(api) || !presentation::ButtonPrompts::publish(api, api.Directory) || !MenuLegends::publish(api) || !PromptWording::start(api))
        return false;
    if (!presentation::ControlHUD::publish(api, api.Directory))
        return false;
    if (!presentation::ColourFilter::publish(api))
        return false;
    if (!presentation::MenuOverlay::publish(api))
        return false;
    if (!presentation::Frontend::publish(api, api.Directory))
        return false;
    if (!presentation::FocusAudio::publish(api, api.Directory))
        return false;
    if (!subtitles::SubtitlePlayback::instance().publish(api, api.Directory))
        return false;
    return subtitles::CaptionRenderer::publish(api);
}

void presentation::Interface::stop()
{
    MenuArtwork::stop();
    PromptWording::stop();
    presentation::Frontend::release();
    presentation::MenuOverlay::release();
    presentation::TitleMenu::release();
}
