#include "SettingsMenu.hpp"
#include "AudioSettings.hpp"
#include <blackout/RetailOptionRows.hpp>
#include <blackout/SetupOptions.hpp>
#include <blackout/ValueScreen.hpp>
namespace audio
{
    bool SettingsMenu::publish(const blackout::ModAPI& api)
    {
        if (!AudioSettings::publish(api))
            return false;
        static constexpr blackout::MenuItem items[]{
            { 0, 3, 72, "blackout-audio/sound_setup", "blackout-audio/audio_output", blackout::ControlKind::Value, 0, AudioSettings::Service },
        };
        static constexpr blackout::OptionsEntry pause{ "blackout-audio/sound_setup", blackout::SoundSetupOptions, 1 };
        static constexpr blackout::RetailOptionRow sliders[]{
            { "sfxVolumeButton", "SFXVolume", "Sound_Volume" },
            { "musicVolumeButton", "MusicVolume", "Music_Volume" }
        };
        static constexpr blackout::RetailOptionRows volume{ sliders, std::size(sliders) };
        return api.publishService(blackout::RetailOptionRows::serviceName("PauseMenuOptionXbox", blackout::SoundSetupOptions).c_str(), &volume) &&
               blackout::ValueScreen<items>::publish(api, blackout::SoundSetupOptions, AudioSettings::controls()) &&
               api.publishService((blackout::OptionsPagePrefix("PauseMenuOptionXbox") + "sound").c_str(), &pause);
    }
}
