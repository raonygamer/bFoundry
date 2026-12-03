#include <blackout/ModAPI.hpp>
#include <blackout/ModSettings.hpp>

namespace
{
    // the rows of this mod's page under Options > MOD SETTINGS, saved between sessions
    constexpr blackout::ModSetting s_Settings[]{
        blackout::ModSetting::toggle("greeting", "GREETING", true),
        blackout::ModSetting::range("strength", "STRENGTH", 100, 50, 150, 10, "%"),
    };
    using Settings = blackout::ModSettingsPage<s_Settings>;

    const blackout::ModAPI* s_API{};
}

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    if (!blackout::compatible(api))
        return false;
    s_API = api;
    return Settings::publish(*api, "@MOD_TITLE@");
}

BLACKOUT_EXPORT void BlackoutEvent(const blackout::EventInfo* event)
{
    if (event->Type == blackout::Event::LevelEntered && Settings::enabled(0))
        s_API->log("Hello from @MOD_ID@");
}
