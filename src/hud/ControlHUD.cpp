#include "Features.hpp"
#include <blackout/ModAPI.hpp>
#include "mods/services/Providers.hpp"
#include <algorithm>
#include <array>
namespace {
void Draw(const mods::HUDCanvas& hud) {
    constexpr std::array actions{14, 11, 6, 2, 0, 7, 15};
    float y = hud.Bottom - (hud.Keyboard ? 0 : 54 * hud.Scale);
    for (int action : actions) {
        if (hud.Keyboard ? !hud.bound(action) : action == hud.LeftTrigger || action == hud.RightTrigger) continue;
        y -= 21 * hud.Scale;
        hud.hint(action, hud.X, y, hud.Scale, hud.Keyboard);
    }
    if (hud.Keyboard) return;
    float separation = std::max(105 * hud.Scale, 32 * hud.Scale + hud.labelWidth(hud.LeftTrigger, hud.Scale));
    for (int i = 0; i < 2; ++i) {
        float x = hud.X + i * separation;
        hud.hint(i ? hud.RightTrigger : hud.LeftTrigger, x, hud.Bottom - 45 * hud.Scale, hud.Scale, false);
        hud.track(hud.Gauges, i, x, hud.Bottom - 12 * hud.Scale, hud.Scale);
    }
}
constexpr mods::HUDProvider s_Provider{Draw};
}
bool RegisterControlHUD(const blackout::ModAPI* api, const char*) {
    return api->PublishService(api->Owner, "hud.controls.1", &s_Provider);
}
