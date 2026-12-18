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

        /// First film player state in which a skip may be requested.
        constexpr std::uint32_t FirstState = 2;
        constexpr std::uint32_t LastState = 0x1C; ///< Final player state accepted for the current film.

        /// Filename prefixes of the publisher logos and opening movie.
        constexpr std::array<std::string_view, 2> Intros = { "LO_", "02_" };

        std::atomic<bool> Skipping = false; ///< Whether film updates should request a skip.

        /// Requests a button-style skip for an active intro, ignoring looping backgrounds.
        ///
        /// @note The front end's film index selects the background flag. The player carries the name, playback
        ///       state and skip request.
        /// @param state Live front end updated by the game's film player.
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
                        Logger::Debug("cinematics: skipped {}", name);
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
