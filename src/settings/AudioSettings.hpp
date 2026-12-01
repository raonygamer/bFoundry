#pragma once
#include <atomic>
#include <blackout/ModAPI.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/SettingValues.hpp>
#include <mutex>

namespace audio
{
    class AudioSettings
    {
    public:
        enum class SpeakerMode
        {
            Automatic,
            Stereo,
            Surround,
            Mono
        };
        static constexpr char Service[] = "settings.values.audio.1";
        static const blackout::SettingValues& controls();
        static bool publish(const blackout::ModAPI& api);

    private:
        static void apply(int index);
        static void value(int control, int step, char* text, std::size_t size);
        static void reset();
        static const blackout::Preferences* s_Preferences;

        static std::atomic<SpeakerMode> s_Mode;
        static void configure(std::uint32_t selection, std::uint32_t destinations, float* matrix, bool& surround, bool& mono);
        static std::mutex s_Mutex;
        static int s_Index;
    };
}
