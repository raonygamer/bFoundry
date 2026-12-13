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
        /// Interception point after the draw has prepared the film rectangle and before submission.
        ///
        /// @note At 0x00121A9B BLACK executes `lea ecx, [esp+0x60]`, `push ecx`, then `lea edx, [esp+0x4C]`.
        constexpr game::CodeSite SubmitFilm = { 0x00121A9B, "8D 4C 24 60 51 8D 54 24 4C" };

        /// Draw stack at SubmitFilm.
        ///
        /// @note The rectangle occupies ESP+0x50 through ESP+0x5C at this instruction.
        struct FilmBatch
        {
            Padding<0x50> Unknown0; ///< Stack temporaries preceding the rectangle.
            float Left,             ///< Destination's left edge before horizontal fitting.
                Top,                ///< Destination's upper edge before cropping.
                Right,              ///< Destination's right edge before horizontal fitting.
                Bottom;             ///< Destination's lower edge before cropping.
        };

        static_assert(offsetof(FilmBatch, Left) == 0x50 && offsetof(FilmBatch, Bottom) == 0x5C);

        /// Publisher logo index in the front end's film list, always framed at 4:3.
        constexpr std::uint32_t LogoFilm = 1;
        constexpr float Narrow = 4.f / 3.f; ///< Original picture aspect for logos and uncropped films.
        constexpr float Wide = 16.f / 9.f;  ///< Widest aspect used for menu backgrounds.

        std::atomic<FilmScale> Scale = FilmScale::Fill; ///< Widescreen preference sampled on the drawing thread.

        /// Resizes a span without moving its midpoint.
        ///
        /// @param first First edge, adjusted in place.
        /// @param last Opposite edge, adjusted in place.
        /// @param factor Multiplier of the distance between the edges.
        void ScaleSpan(float& first, float& last, float factor)
        {
            const float middle = std::midpoint(first, last);
            first = middle + (first - middle) * factor;
            last = middle + (last - middle) * factor;
        }

        /// Centers the selected film fit, leaving displays near 4:3 unchanged.
        ///
        /// @param context Live registers with ESP pointing at the draw's FilmBatch.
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
