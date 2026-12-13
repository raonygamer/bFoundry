#include <foundry/debug/FilmControl.hpp>

#include <foundry/black/FrontEnd.hpp>

#include <cstring>

namespace foundry::debug
{
    namespace
    {
        /// @return The current playback state, or null outside the front end.
        black::FrontEndState* GetPlayer()
        {
            return black::FrontEnd::Get() ? black::FrontEndState::Get() : nullptr;
        }
    }

    std::string FilmControl::GetName(std::uint32_t film)
    {
        constexpr std::uint32_t RandomBackground = 2;
        if (!film || film >= black::FrontEnd::FilmCount)
        {
            return "?";
        }
        if (film == RandomBackground)
        {
            return "(menu background)";
        }
        const black::FilmEntry* const entries = black::FrontEnd::Films.Get();
        const char* const format = entries ? entries[film].NameFormat.Get() : nullptr;
        if (!format)
        {
            return "?";
        }
        std::string name(format, strnlen(format, 32));
        for (std::size_t part; (part = name.find("_%s")) != std::string::npos;)
        {
            name.erase(part, 3);
        }
        return name;
    }

    bool FilmControl::IsPlaying(const black::FilmPlayer& player) noexcept
    {
        return player.State >= 2 && player.State <= 0x1C;
    }

    bool FilmControl::Play(std::uint32_t film)
    {
        black::FrontEndState* const state = GetPlayer();
        if (!state || film == 0 || film >= black::FrontEnd::FilmCount)
        {
            return false;
        }
        pendingFilm = 0;
        if (state->StartedFilm != film)
        {
            state->Film = film;
            return true;
        }
        if (!black::GameTimer::Frame)
        {
            return false;
        }
        owner = GPointer<black::FrontEndState>::Of(state);
        pendingFilm = film;
        stoppedAt = *black::GameTimer::Frame;
        state->Film = 0;
        return true;
    }

    bool FilmControl::Stop()
    {
        pendingFilm = 0;
        if (black::FrontEndState* const state = GetPlayer())
        {
            state->Film = 0;
            return true;
        }
        return false;
    }

    bool FilmControl::Skip()
    {
        if (black::FrontEndState* const state = GetPlayer(); state && IsPlaying(state->Films))
        {
            pendingFilm = 0;
            state->Films.Skip = 1;
            return true;
        }
        return false;
    }

    bool FilmControl::Restart()
    {
        const black::FrontEndState* const state = GetPlayer();
        return state && Play(state->StartedFilm);
    }

    bool FilmControl::SetLooping(bool enabled)
    {
        if (black::FrontEndState* const state = GetPlayer())
        {
            state->LoopFilm = enabled ? 1 : 0;
            return true;
        }
        return false;
    }

    bool FilmControl::IsLooping() const
    {
        const black::FrontEndState* const state = GetPlayer();
        return state && state->LoopFilm;
    }

    void FilmControl::Frame()
    {
        if (pendingFilm == 0 || stoppedAt == *black::GameTimer::Frame)
        {
            return;
        }
        if (black::FrontEndState* const state = GetPlayer(); state && owner.Get() == state && !state->Film)
        {
            state->Film = pendingFilm;
        }
        pendingFilm = 0;
    }
}
