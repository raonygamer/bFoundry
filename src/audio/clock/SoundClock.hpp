#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/PlaybackState.hpp>

namespace audio
{
    class SoundClock
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::PlaybackState& playback);

    private:
        static void sample(X86Context* cpu, std::uint8_t* base);
        static blackout::GuestFunction s_Sample;
    };
}
