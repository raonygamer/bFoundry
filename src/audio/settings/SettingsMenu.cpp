#include "SettingsMenu.hpp"
#include "AudioSettings.hpp"
#include "i18n/game/RetailText.hpp"
#include <blackout/RetailOptionRows.hpp>
#include <blackout/SetupOptions.hpp>
#include <blackout/ValueScreen.hpp>

namespace audio
{
    bool SettingsMenu::publish(const blackout::ModAPI& api)
    {
        constexpr std::uint32_t audioSetupID = 0xBA89DE5C;
        if (!localization::RetailText::instance().bind(audioSetupID, "blackout-audio/sound_setup"))
            return false;
        if (!AudioSettings::publish(api))
            return false;
        static constexpr blackout::MenuItem s_Items[]{
            { 0, 3, 72, "blackout-audio/sound_setup", "blackout-audio/audio_output", blackout::ControlKind::Value, 0, AudioSettings::Service },
        };
        static constexpr blackout::OptionsEntry s_Pause{ "blackout-audio/sound_setup", blackout::SoundSetupOptions, 1 };
        static constexpr blackout::RetailOptionRow s_Sliders[]{
            { "sfxVolumeButton", "SFXVolume", "Sound_Volume" },
            { "musicVolumeButton", "MusicVolume", "Music_Volume" }
        };
        static constexpr blackout::RetailOptionRows s_Volume{ s_Sliders, std::size(s_Sliders) };
        return api.publishService(blackout::RetailOptionRows::serviceName("PauseMenuOptionXbox", blackout::SoundSetupOptions).c_str(), &s_Volume) &&
               blackout::ValueScreen<s_Items>::publish(api, blackout::SoundSetupOptions, AudioSettings::controls()) &&
               api.publishService((blackout::optionsPagePrefix("PauseMenuOptionXbox") + "sound").c_str(), &s_Pause);
    }
}
