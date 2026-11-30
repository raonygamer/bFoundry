#include <blackout/ModAPI.hpp>
#include "Features.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    if (!RegisterButtonPrompts(api, directory)) return false;
    if (!RegisterControlHUD(api, directory)) return false;
    if (!RegisterFrontend(api, directory)) return false;
    if (!RegisterFocusAudio(api, directory)) return false;
    if (!RegisterSubtitles(api, directory)) return false;
    return RegisterCaptionRenderer(api);
}
