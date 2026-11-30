#include "flash/FlashService.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*) {
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) &&
           ui::FlashService::instance().publish(*api);
}

BLACKOUT_EXPORT void BlackoutUnload() {
    ui::FlashService::instance().release();
}
