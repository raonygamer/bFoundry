#include <blackout/cinematics/IntroSkip.hpp>

#include <blackout/black/Black.hpp>

#include <blackout/fixes/FilmUpdate.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>

#include <blackout/Logger.hpp>

#include <atomic>
#include <cstring>
#include <string_view>

namespace blackout::cinematics
{
    namespace
    {
        namespace layout = fixes::layout;

        // The film player's states from its film's start to its end.
        constexpr std::uint32_t FirstState = 2;
        constexpr std::uint32_t LastState = 0x1C;

        constexpr std::array<std::string_view, 2> Intros = { "LO_", "02_" };

        std::atomic<bool> s_Skipping = false;

        void skipIntro(layout::FrontEnd& frontEnd)
        {
            if (!s_Skipping.load(std::memory_order_relaxed))
            {
                return;
            }
            layout::FilmPlayer& player = frontEnd.Films;
            if (player.State < FirstState || player.State > LastState || frontEnd.Film >= layout::FilmCount)
            {
                return;
            }
            const layout::FilmEntry* const films = black::FrontEnd::films.get();
            if (films[frontEnd.Film].Background)
            {
                return;
            }
            const std::string_view name(player.Name, strnlen(player.Name, sizeof(player.Name)));
            for (std::string_view intro : Intros)
            {
                if (name.starts_with(intro))
                {
                    if (!player.Skip)
                    {
                        Logger::info("cinematics: skipped {}", name);
                    }
                    player.Skip = 1;
                    return;
                }
            }
        }
    }

    bool skipIntros(fixes::FilmUpdate& films)
    {
        return films.add("skipping the intros", &skipIntro);
    }

    void setSkipIntros(bool skipping) noexcept
    {
        s_Skipping = skipping;
    }

    bool skipsIntros() noexcept
    {
        return s_Skipping.load(std::memory_order_relaxed);
    }
}
