#pragma once
#include <blackout/MenuTimeline.hpp>
#include <blackout/ModAPI.hpp>

namespace presentation
{
    class Frontend
    {
    public:
        static bool publish(const blackout::ModAPI& api, const char* directory);

        static void release();

    private:
        static const blackout::ModAPI* s_API;
        static blackout::ServiceLease s_Motion;
        static std::uint32_t advance(const blackout::MenuTimeline& timeline, std::uint32_t elapsed);
        static bool introPlaying(const blackout::MenuTimeline& timeline);
        static bool s_IntroFinished;
    };
}
