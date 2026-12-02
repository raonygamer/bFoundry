#include "MoviePageState.hpp"
#include "ui/flash/StageProjection.hpp"
#include <blackout/RetailGameState.hpp>
#include <cstring>

namespace ui
{
    namespace
    {
        bool interactive(const char* page)
        {
            static constexpr const char* s_Films[] = { "FMVPlayer", "BootSequence", "IntroCredits", "BlackIntroSequence" };
            return *page && std::ranges::none_of(s_Films, [page](const char* film)
            {
                return _strnicmp(page, film, std::strlen(film)) == 0;
            });
        }
    }

    bool MovieFrontend::toStage(float& x, float& y) const
    {
        StageProjection projection{};
        if (!StageProjection::forPage(Page, projection))
            return false;
        x = x / projection.ScaleX - projection.Inset;
        y /= projection.ScaleY;
        return true;
    }

    bool MoviePageState::update(const MovieFrontend* frontend, const blackout::SceneSnapshot* snapshot)
    {
        const bool menu = frontend && interactive(frontend->Page.Page);
        const auto game = *retail::Game::Current;
        const bool paused = menu && game && !game->inFrontend() && (m_Paused || _strnicmp(frontend->Page.Page, "Pause", 5) == 0);
        if (snapshot && paused != m_Paused)
            snapshot->hold(paused);
        m_Paused = paused;
        return menu;
    }

    void MoviePageState::release(const blackout::SceneSnapshot* snapshot)
    {
        if (snapshot && m_Paused)
            snapshot->hold(false);
        m_Paused = false;
    }
}
