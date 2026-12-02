#pragma once
#include <cstdint>

namespace blackout
{
    // Device workers may query this independently while presentation is stalled.
    struct PlaybackState
    {
        // Even revisions are running. Each suspend and resume advances the revision.
        std::uint64_t (*Revision)();

        std::uint64_t revision() const
        {
            return Revision();
        }

        bool suspended() const
        {
            return (revision() & 1) != 0;
        }
    };

    inline constexpr char PlaybackStateService[] = "playback.state.1";
}
