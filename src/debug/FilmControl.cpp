#include <foundry/debug/FilmControl.hpp>

#include <foundry/black/FrontEnd.hpp>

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
