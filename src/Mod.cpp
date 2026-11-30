#include <blackout/ModAPI.hpp>
#include "controls/Bindings.hpp"
#include "dualsense/DualSense.hpp"

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api)) return false;
    if (!input::Bindings::publish(*api, directory)) return false;
    if (!input::DualSense::publish(*api, directory)) return false;
    return true;
}
