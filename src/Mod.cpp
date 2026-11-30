#include "movie/MoviePlayback.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory) {
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) &&
           cinematics::MoviePlayback::instance().load(*api, directory);
}

BLACKOUT_EXPORT void BlackoutUnload() {
    cinematics::MoviePlayback::instance().unload();
}
