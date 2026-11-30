#include <blackout/ModAPI.hpp>
#include "prompts/ButtonPrompts.hpp"
#include "hud/ControlHUD.hpp"
#include "focusaudio/FocusAudio.hpp"
#include "frontend/Frontend.hpp"
#include "subtitles/CaptionRenderer.hpp"
#include "subtitles/SubtitlePlayback.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    if (!presentation::ButtonPrompts::publish(*api, directory)) return false;
    if (!presentation::ControlHUD::publish(*api, directory)) return false;
    if (!presentation::Frontend::publish(*api, directory)) return false;
    if (!presentation::FocusAudio::publish(*api, directory)) return false;
    if (!subtitles::SubtitlePlayback::instance().publish(*api, directory)) return false;
    return subtitles::CaptionRenderer::publish(*api);
}
