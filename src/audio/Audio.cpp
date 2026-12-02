#include "Audio.hpp"
#include "clock/SoundClock.hpp"
#include "settings/SettingsMenu.hpp"

bool audio::Audio::start(const blackout::ModAPI& api, const blackout::PlaybackState& playback)
{
    return audio::SettingsMenu::publish(api) && SoundClock::start(api, playback);
}
