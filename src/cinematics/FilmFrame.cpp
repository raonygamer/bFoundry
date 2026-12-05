#include <blackout/cinematics/FilmFrame.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/interface/HUDLayout.hpp>

#include <blackout/HookGroup.hpp>
#include <blackout/Padding.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <numeric>

namespace blackout::cinematics
{
    namespace
    {
        namespace layout = fixes::layout;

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

        std::atomic<FilmScale> s_Scale = FilmScale::Fill;

        // Scales the span from first to last about its middle.
        void scale(float& first, float& last, float factor)
        {
            const float middle = std::midpoint(first, last);
            first = middle + (first - middle) * factor;
            last = middle + (last - middle) * factor;
        }

        void submitFilm(bjit::InstructionContext& context)
        {
            const interface::layout::Display* const display = interface::layout::Display::current();
            const float aspect = display && display->Aspect > 0.f ? display->Aspect : Narrow;
            // Past 4:3, with some slack for rounding.
            if (aspect <= 1.34f)
            {
                return;
            }
            const auto frontEnd = bjit::load<bjit::Address>(layout::FrontEnd::Current);
            const std::uint32_t film = frontEnd != 0 ? bjit::toPointer<const layout::FrontEnd>(frontEnd)->Film : layout::FilmCount;
            const auto* films = bjit::toPointer<const layout::FilmEntry>(layout::FilmTable);
            float x = Narrow / aspect;
            float y = 1.f;
            if (film < layout::FilmCount && films[film].Background)
            {
                x = std::min(1.f, Wide / aspect);
            }
            else if (film != LogoFilm && s_Scale.load(std::memory_order_relaxed) == FilmScale::Fill)
            {
                // The frame's width, the film's height growing alike.
                y = 1.f / x;
                x = 1.f;
            }
            auto* batch = bjit::toPointer<FilmBatch>(context.registerValue(bjit::Register::ESP));
            if (x != 1.f)
            {
                scale(batch->Left, batch->Right, x);
            }
            if (y != 1.f)
            {
                scale(batch->Top, batch->Bottom, y);
            }
        }
    }

    bool fitFilms(HookGroup& hooks)
    {
        constexpr std::array sites = { SubmitFilm };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "fitting the films to the frame", sites))
        {
            return false;
        }
        hooks.hookInstruction(SubmitFilm.Address, &submitFilm);
        return true;
    }

    void setFilmScale(FilmScale scale) noexcept
    {
        s_Scale = scale;
    }

    FilmScale filmScale() noexcept
    {
        return s_Scale;
    }
}
