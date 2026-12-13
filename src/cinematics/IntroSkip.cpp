#include <foundry/cinematics/IntroSkip.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/black/FrontEnd.hpp>
#include <foundry/fixes/FilmUpdate.hpp>

#include <foundry/Logger.hpp>

#include <atomic>
#include <cstring>
#include <string_view>

namespace foundry::cinematics
{
    namespace
    {

        // The film player's states from its film's start to its end.
        constexpr std::uint32_t FirstState = 2;
        constexpr std::uint32_t LastState = 0x1C;

        constexpr std::array<std::string_view, 2> Intros = { "LO_", "02_" };

        std::atomic<bool> Skipping = false;

        void SkipIntro(black::FrontEndState& state)
        {
            if (!Skipping.load(std::memory_order_relaxed))
            {
                return;
            }
            black::FilmPlayer& player = state.Films;
            if (player.State < FirstState || player.State > LastState || state.Film >= black::FrontEnd::FilmCount)
            {
                return;
            }
            const black::FilmEntry* const films = black::FrontEnd::Films.Get();
            if (films[state.Film].Background)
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
                        Logger::Info("cinematics: skipped {}", name);
                    }
                    player.Skip = 1;
                    return;
                }
            }
        }
    }

    bool SkipIntros(fixes::FilmUpdate& films)
    {
        return films.Add("skipping the intros", &SkipIntro);
    }

    void SetSkipIntros(bool skipping) noexcept
    {
        Skipping = skipping;
    }

    bool SkipsIntros() noexcept
    {
        return Skipping.load(std::memory_order_relaxed);
    }
}
