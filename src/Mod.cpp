#include "focusaudio/FocusAudio.hpp"
#include "frontend/ColourFilter.hpp"
#include "frontend/Frontend.hpp"
#include "frontend/MenuOverlay.hpp"
#include "hud/ControlHUD.hpp"
#include "menu/TitleMenu.hpp"
#include "prompts/ButtonPrompts.hpp"
#include "settings/SettingsMenu.hpp"
#include "subtitles/CaptionRenderer.hpp"
#include "subtitles/SubtitlePlayback.hpp"
#include <blackout/LocalizationAssets.hpp>
#include <blackout/ModAPI.hpp>

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory)
{
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api))
        return false;
    if (!blackout::LocalizationAssets::publish(*api, "assets/translations/menu.json"))
        return false;
    if (!presentation::SettingsMenu::publish(*api))
        return false;
    if (!presentation::TitleMenu::publish(*api))
        return false;
    if (!presentation::ButtonPrompts::publish(*api, directory))
        return false;
    if (!presentation::ControlHUD::publish(*api, directory))
        return false;
    if (!presentation::ColourFilter::publish(*api))
        return false;
    if (!presentation::MenuOverlay::publish(*api))
        return false;
    if (!presentation::Frontend::publish(*api, directory))
        return false;
    if (!presentation::FocusAudio::publish(*api, directory))
        return false;
    if (!subtitles::SubtitlePlayback::instance().publish(*api, directory))
        return false;
    return subtitles::CaptionRenderer::publish(*api);
}

BLACKOUT_EXPORT void BlackoutUnload()
{
    presentation::Frontend::release();
    presentation::MenuOverlay::release();
    presentation::TitleMenu::release();
}
