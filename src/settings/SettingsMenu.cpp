#include "SettingsMenu.hpp"
#include "AudioSettings.hpp"
#include <blackout/SettingsCatalog.hpp>
namespace audio
{
    bool SettingsMenu::publish(const blackout::ModAPI& api)
    {
        if (!AudioSettings::publish(api))
            return false;
        static constexpr blackout::MenuItem items[]{
            { 0, 3, 72, "GENERAL", "AUDIO OUTPUT", blackout::ControlKind::Value, 0, AudioSettings::Service },
        };
        static constexpr blackout::SettingsCatalog catalog{ items, std::size(items) };
        return api.publishService("menu.settings.2.audio", &catalog);
    }
}
