#include <blackout/ModAPI.hpp>
#include "Features.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    if (!RegisterBindings(api, directory)) return false;
    if (!RegisterDualSense(api, directory)) return false;
    return true;
}
