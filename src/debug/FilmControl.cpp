#include <foundry/debug/FilmControl.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>

#include <runner/Disc.hpp>

#include <cstring>

namespace foundry::debug
{
    namespace
    {
        /// The title chooses a background from the available weapons at USA 0x20ED70.
        constexpr std::uint32_t RandomBackground = 2;

        /// @return The current playback state, or null outside the front end.
        black::FrontEndState* GetPlayer()
        {
            return black::FrontEnd::Get() ? black::FrontEndState::Get() : nullptr;
        }
    }

    std::string FilmControl::GetName(std::uint32_t film)
    {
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

    bool FilmControl::IsAvailable(std::uint32_t film)
    {
        using black::FrontEnd;
        using black::Language;
        const auto* disc = GetRunner().Disc;
        if (!film || film >= FrontEnd::FilmCount || !disc || !FrontEnd::Films || !FrontEnd::PALFilms || !Language::Current)
            return false;
        if (film == RandomBackground)
            return true;
        const auto pattern = FrontEnd::Films[film].NameFormat;
        if (!pattern)
            return false;
        const std::string_view format(pattern.Get(), strnlen(pattern.Get(), 32));
        const auto suffix = format.find("_%s");
        if (suffix == std::string_view::npos)
            return false;
        auto stem = format.substr(0, suffix);
        const auto language = *Language::Current;
        // USA 0x20EE7E drops the French alternate prefix in other languages.
        if (language != 4 && stem.starts_with('F'))
            stem.remove_prefix(1);
        std::string path = "videos/";
        path += stem;
        path += *FrontEnd::PALFilms ? "_P" : "_N";
        if (format.substr(suffix) == "_%s_%s")
        {
            if (!FrontEnd::FilmLanguages || language >= FrontEnd::FilmLanguages->size())
                return false;
            const auto code = (*FrontEnd::FilmLanguages)[language];
            if (!code)
                return false;
            path += '_';
            path.append(code.Get(), strnlen(code.Get(), 2));
        }
        // USA 0x1F3634 builds D:/videos/<name>.xmv before asking the disc for the stream.
        path += ".xmv";
        return disc->Contains(path);
    }

    bool FilmControl::IsPlaying(const black::FilmPlayer& player) noexcept
    {
        return player.State >= 2 && player.State <= 0x1C;
    }

    bool FilmControl::Play(std::uint32_t film)
    {
        black::FrontEndState* const state = GetPlayer();
        if (!state || !IsAvailable(film))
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
