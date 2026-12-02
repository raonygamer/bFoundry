#pragma once
#include <blackout/FlashClip.hpp>

namespace ui
{
    struct MoviePlayer
    {
        static const blackout::GPointer<blackout::GPointer<const MoviePlayer>> Current;
        static constexpr blackout::GPointer<const unsigned> Ready{ 0x2ed408 };
        blackout::Padding<0x18> BeforeMovies;
        blackout::GPointer<const blackout::movie::ClipHandle> Movies;

        static blackout::movie::ClipHandle level(int requested)
        {
            using namespace blackout::movie;
            const auto player = *Current;
            for (auto clip = player && player->Movies ? *player->Movies : ClipHandle{}; clip; clip = clip->Next)
                if (depth(clip) == requested)
                    return clipType(clip) == MovieType ? clip : ClipHandle{};
            return {};
        }
    };

    inline constexpr blackout::GPointer<blackout::GPointer<const MoviePlayer>> MoviePlayer::Current{ 0x2ec988 };
    static_assert(offsetof(MoviePlayer, Movies) == 0x18);
}
