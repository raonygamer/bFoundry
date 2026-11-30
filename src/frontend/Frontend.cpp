#include "Features.hpp"
#include <blackout/ModAPI.hpp>
#include "mods/services/Providers.hpp"
#include <algorithm>
namespace {
constexpr mods::FrontendTiming s_Timing{[](uint32_t elapsed) { return elapsed + 5 * std::min(elapsed, 50u); }};
}
bool RegisterFrontend(const blackout::ModAPI* api, const char*) {
    return api->PublishService(api->Owner, "frontend.timing.1", &s_Timing);
}
