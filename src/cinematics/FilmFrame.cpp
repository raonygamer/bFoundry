#include <foundry/cinematics/FilmFrame.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Padding.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <numeric>

namespace foundry::cinematics
{
    namespace
    {
        // The film's draw, once it has made the frame's rectangle on its stack, before it
        // submits it: lea ecx, [esp+0x60]; push ecx; lea edx, [esp+0x4C].
        constexpr game::CodeSite SubmitFilm = { 0x00121A9B, "8D 4C 24 60 51 8D 54 24 4C" };

        // The draw's stack there.
        struct FilmBatch
        {
            Padding<0x50> Unknown0;
            float Left, Top, Right, Bottom;
        };

        static_assert(offsetof(FilmBatch, Left) == 0x50 && offsetof(FilmBatch, Bottom) == 0x5C);

        // The publishers' logos, which stay 4:3.
        constexpr std::uint32_t LogoFilm = 1;
        constexpr float Narrow = 4.f / 3.f;
        constexpr float Wide = 16.f / 9.f;

        std::atomic<FilmScale> Scale = FilmScale::Fill;

        // Scales the span from first to last about its middle.
        void ScaleSpan(float& first, float& last, float factor)
        {
            const float middle = std::midpoint(first, last);
            first = middle + (first - middle) * factor;
            last = middle + (last - middle) * factor;
        }

        void OnSubmitFilm(bjit::hook::InstructionContext& context)
        {
            const black::Display* const display = black::Display::Get();
            const float aspect = display && display->Aspect > 0.f ? display->Aspect : Narrow;
            // Past 4:3, with some slack for rounding.
            if (aspect <= 1.34f)
            {
                return;
            }
            const black::FrontEndState* const state = black::FrontEndState::Get();
            const std::uint32_t film = state ? state->Film : black::FrontEnd::FilmCount;
            const black::FilmEntry* const films = black::FrontEnd::Films.Get();
            float x = Narrow / aspect;
            float y = 1.f;
            if (film < black::FrontEnd::FilmCount && films[film].Background)
            {
                x = std::min(1.f, Wide / aspect);
            }
            else if (film != LogoFilm && Scale.load(std::memory_order_relaxed) == FilmScale::Fill)
            {
                // The frame's width, the film's height growing alike.
                y = 1.f / x;
                x = 1.f;
            }
            auto* batch = bjit::guest::ToPointer<FilmBatch>(context.GetRegister(bjit::guest::Register::ESP));
            if (x != 1.f)
            {
                ScaleSpan(batch->Left, batch->Right, x);
            }
            if (y != 1.f)
            {
                ScaleSpan(batch->Top, batch->Bottom, y);
            }
        }
    }

    bool FitFilms(HookGroup& hooks)
    {
        constexpr std::array Sites = { SubmitFilm };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "fitting the films to the frame", Sites))
        {
            return false;
        }
        hooks.HookInstruction(SubmitFilm.Address, &OnSubmitFilm);
        return true;
    }

    void SetFilmScale(FilmScale scale) noexcept
    {
        Scale = scale;
    }

    FilmScale GetFilmScale() noexcept
    {
        return Scale;
    }
}
