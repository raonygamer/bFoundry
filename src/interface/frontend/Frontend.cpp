#include "Frontend.hpp"
#include "MenuOverlay.hpp"
#include "MenuRails.hpp"
#include "interface/hud/GameCanvas.hpp"
#include "interface/hud/HUDLayers.hpp"
#include "interface/prompts/MenuArtwork.hpp"
#include "interface/settings/InterfaceSettings.hpp"
#include "ui/animation/MovieInterpolation.hpp"
#include "ui/animation/PreviewStage.hpp"
#include "ui/menu/ProgressBars.hpp"
#include <algorithm>
#include <blackout/ClipMotion.hpp>
#include <blackout/FlashClip.hpp>
#include <blackout/MenuAnimationRate.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/PresentationServices.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <cstring>
#include <utility>

namespace
{
    constexpr mods::FrontendPresentation s_Timing{ [](uint32_t elapsed)
    {
        return elapsed + 5 * std::min(elapsed, 50u);
    }, presentation::InterfaceSettings::menuAnimations };

    // the movie being drawn holds the menu page
    bool s_PageMovie{};

    bool holdsPage(std::uint32_t root)
    {
        using namespace blackout::movie;
        constexpr int menuLevel = 4;
        const ClipHandle movie(root);
        const auto page = *retail::MenuRequest::Current;
        return page && page->Page[0] && clipType(movie) == MovieType && depth(movie) == menuLevel;
    }
}

bool presentation::Frontend::s_IntroFinished;

void presentation::Frontend::release()
{
    s_IntroFinished = false;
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
        elapsed = static_cast<std::uint32_t>(std::min<std::uint64_t>(UINT32_MAX, std::uint64_t(elapsed) * InterfaceSettings::animationSpeed()));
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
    static constexpr blackout::MenuDrawProvider s_Draw{ [](const blackout::MenuDraw& draw)
    {
        auto movie = draw;
        movie.IsAnchor = MenuArtwork::isAnchor;
        ui::MovieInterpolation::instance().begin(movie, true);
        ui::PreviewStage::instance().present(movie);
        MenuArtwork::capture(movie.Root);
        MenuOverlay::onMovieDraw(draw.Root);
        s_PageMovie = holdsPage(movie.Root);
        // the pause menu stands over the game's HUD
        if (s_PageMovie && ui::PreviewStage::instance().worldBehind())
            HUDLayers::drawBeneathMenu();
    },
                                                        []
    {
        MenuArtwork::draw();
        if (std::exchange(s_PageMovie, false))
            presentation::GameCanvas::instance().drawInMovie([](const blackout::HUDCanvas& canvas)
            {
                if (ui::ProgressBars::visible())
                    ui::ProgressBars::draw(canvas);
                presentation::MenuOverlay::drawInPage(canvas);
            });
        ui::PreviewStage::instance().restore();
        ui::MovieInterpolation::instance().end();
    } };
    static constexpr blackout::MenuTimelineProvider s_Timeline{ advance, MenuRails::place };
    static constexpr blackout::MenuAnimationRate s_Rate{ InterfaceSettings::animationSpeed };
    return api.publishService(blackout::MenuAnimationRateService, &s_Rate) && api.publishService(blackout::MenuDrawService, &s_Draw) && api.publishService(mods::FrontendService, &s_Timing) && api.publishService(blackout::MenuTimelineService, &s_Timeline);
}
