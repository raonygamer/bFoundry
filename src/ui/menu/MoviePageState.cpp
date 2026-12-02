#include "MoviePageState.hpp"
#include "ui/flash/StageGeometry.hpp"
#include <blackout/RetailGameState.hpp>
#include <cstring>

namespace ui
{
    namespace
    {
        struct RetailDisplay
        {
            static const blackout::GPointer<blackout::GPointer<const RetailDisplay>> Current;
            blackout::Padding<0x0C> BeforeMode;
            std::uint8_t Widescreen;
            blackout::Padding<0xD428 - 0x0D> BeforeSize;
            std::int32_t Width, Height;

            bool toStage(const retail::MenuRequest& page, float& x, float& y) const
            {
                if (!(page.StageScaleX > 0 && page.StageScaleY > 0))
                    return false;
                x = x * Width / page.StageScaleX - (Widescreen ? StageGeometry::horizontalInset() : 0.f);
                y = y * Height / page.StageScaleY;
                return true;
            }
        };

        constexpr blackout::GPointer<blackout::GPointer<const RetailDisplay>> RetailDisplay::Current{ 0x2D67F4 };
        static_assert(offsetof(RetailDisplay, Widescreen) == 0x0C && offsetof(RetailDisplay, Width) == 0xD428);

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
        const auto display = *RetailDisplay::Current;
        return display && display->toStage(Page, x, y);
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
