#include "AudioSettings.hpp"
#include <algorithm>
#include <array>
#include <blackout/PresentationServices.hpp>
#include <blackout/SettingValues.hpp>
#include <cstdio>

namespace audio
{
    namespace
    {
        using Mode = AudioSettings::SpeakerMode;

        struct Choice
        {
            Mode Output;
            const char* Name;
        };

        constexpr std::array s_Choices{ Choice{ Mode::Automatic, "AUTOMATIC" }, Choice{ Mode::Mono, "MONO" },
                                        Choice{ Mode::Stereo, "2.0 STEREO" }, Choice{ Mode::Surround, "5.1 SURROUND" } };
    }

    const blackout::Preferences* AudioSettings::s_Preferences{};
    std::atomic<Mode> AudioSettings::s_Mode{ Mode::Automatic };
    std::mutex AudioSettings::s_Mutex;
    int AudioSettings::s_Index{};

    void AudioSettings::apply(int index)
    {
        s_Index = index;
        auto mode = s_Choices[index].Output;
        s_Preferences->write({ "audio_output", blackout::PreferenceType::Integer, static_cast<int>(mode) });
        s_Mode.store(mode);
    }

    void AudioSettings::value(int, int step, char* text, std::size_t size)
    {
        std::lock_guard lock(s_Mutex);
        constexpr int count = static_cast<int>(s_Choices.size());
        if (step)
            apply((s_Index + step % count + count) % count);
        std::snprintf(text, size, "%s", s_Choices[s_Index].Name);
    }

    void AudioSettings::reset()
    {
        std::lock_guard lock(s_Mutex);
        apply(0);
    }

    const blackout::SettingValues& AudioSettings::controls()
    {
        static constexpr blackout::SettingValues s_Settings{ value, reset };
        return s_Settings;
    }

    bool AudioSettings::publish(const blackout::ModAPI& api)
    {
        const auto prefs = api.acquireService(blackout::PreferencesService);
        if (!prefs.Interface)
            return false;
        s_Preferences = static_cast<const blackout::Preferences*>(prefs.Interface);
        api.releaseService(prefs);
        blackout::Preference saved[]{ { "audio_output", blackout::PreferenceType::Integer, 0 } };
        s_Preferences->read(saved);
        for (int i = 0; i < static_cast<int>(s_Choices.size()); ++i)
            if (static_cast<int>(s_Choices[i].Output) == saved[0].Value)
                s_Index = i;
        if (!api.publishService(Service, &controls()))
            return false;
        s_Mode.store(s_Choices[s_Index].Output);
        static constexpr mods::AudioRouting s_Routing{ []() -> mods::AudioRouting::Selection
        {
            return static_cast<mods::AudioRouting::Selection>(s_Mode.load());
        }, configure };
        return api.publishService(mods::AudioRoutingService, &s_Routing);
    }

    void AudioSettings::configure(std::uint32_t selection, std::uint32_t destinations, float* matrix, bool& surround, bool& mono)
    {
        const auto mode = static_cast<Mode>(selection);
        if (mode == Mode::Automatic)
            return;
        if (mode == Mode::Surround)
        {
            surround = true;
            return;
        }
        surround = false;
        mono = mode == Mode::Mono;
        constexpr std::array left{ 1.f, 0.f, .707f, 0.f, .707f, 0.f };
        constexpr std::array right{ 0.f, 1.f, .707f, 0.f, 0.f, .707f };
        std::fill_n(matrix, destinations * left.size(), 0.f);
        for (std::uint32_t output = 0; output < std::min(destinations, 2u); ++output)
            for (std::size_t source = 0; source < left.size(); ++source)
                matrix[output * left.size() + source] = mono || destinations == 1 ? (left[source] + right[source]) * .5f : (output ? right[source] : left[source]);
    }
}
