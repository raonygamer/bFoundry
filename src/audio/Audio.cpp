#include "Audio.hpp"
#include "settings/SettingsMenu.hpp"

bool audio::Audio::start(const blackout::ModAPI& api)
{
    return audio::SettingsMenu::publish(api);
}
