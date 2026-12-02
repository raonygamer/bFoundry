#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/PlaybackState.hpp>

namespace audio
{
    class Audio
    {
    public:
        static bool start(const blackout::ModAPI& api, const blackout::PlaybackState& playback);
    };
}
