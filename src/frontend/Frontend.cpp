#include "Frontend.hpp"
#include "MenuRails.hpp"
#include "mods/services/Providers.hpp"
#include "settings/InterfaceSettings.hpp"
#include <algorithm>
#include <blackout/ClipMotion.hpp>
#include <blackout/FlashClip.hpp>
#include <blackout/ModAPI.hpp>
#include <cstring>
namespace
{
    constexpr mods::FrontendPresentation s_Timing{ [](uint32_t elapsed)
    {
        return elapsed + 5 * std::min(elapsed, 50u);
    }, presentation::InterfaceSettings::menuAnimations };
}
bool presentation::Frontend::s_IntroFinished;
const blackout::ModAPI* presentation::Frontend::s_API;
blackout::ServiceLease presentation::Frontend::s_Motion;
void presentation::Frontend::release()
{
    if (s_Motion.Token)
        s_API->releaseService(s_Motion);
    s_Motion = {};
}

bool presentation::Frontend::introPlaying(const blackout::MenuTimeline& timeline)
{
    using namespace blackout::movie;
    const auto playing = [](ClipHandle clip)
    {
        return clipType(clip) == SpriteType && blackout::movie::character(clip) && (clip->Data->Flags & PlayingFlag);
    };
    ClipHandle main(timeline.member(timeline.root(), "Main"));
    return playing(main) || playing(ClipHandle(timeline.member(main.address(), "TextAnim")));
}
std::uint32_t presentation::Frontend::advance(const blackout::MenuTimeline& timeline, std::uint32_t elapsed)
{
    if (!timeline.Page)
    {
        s_IntroFinished = false;
        return elapsed;
    }
    if (InterfaceSettings::menuAnimations())
    {
        if (!_stricmp(timeline.Page, "PressStart") && !timeline.leaving() && !timeline.RequestedPage && introPlaying(timeline))
            return s_Timing.advance(elapsed);
        return elapsed;
    }
    if (!timeline.FrameMilliseconds)
        return elapsed;
    // Play native actions and sounds for each frame, even with transitions disabled.
    unsigned steps = 0;
    while (steps < 150)
    {
        const auto leaving = timeline.leaving();
        if (leaving == 2)
        {
            if (timeline.readInteger("Main._currentframe") == timeline.readInteger("Main._totalframes"))
                break;
        }
        else if (leaving || s_IntroFinished || !introPlaying(timeline))
            break;
        timeline.step();
        ++steps;
    }
    if (timeline.leaving())
        s_IntroFinished = false;
    else if (!introPlaying(timeline))
        s_IntroFinished = true;
    return steps ? 0 : elapsed;
}
bool presentation::Frontend::publish(const blackout::ModAPI& api, const char*)
{
    s_API = &api;
    s_Motion = api.acquireService(blackout::ClipMotionService);
    if (!s_Motion.Interface)
        return false;
    static constexpr blackout::MenuDrawProvider s_Draw{ [](const blackout::MenuDraw& draw)
    {
        static_cast<const blackout::ClipMotion*>(s_Motion.Interface)->begin(draw, InterfaceSettings::menuAnimations());
    },
                                                        []
    {
        static_cast<const blackout::ClipMotion*>(s_Motion.Interface)->end();
    } };
    static constexpr blackout::MenuTimelineProvider s_Timeline{ advance, MenuRails::place };
    return api.publishService(blackout::MenuDrawService, &s_Draw) && api.publishService(mods::FrontendService, &s_Timing) && api.publishService(blackout::MenuTimelineService, &s_Timeline);
}
