#include <foundry/fixes/FrontEnd.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/fixes/FilmUpdate.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <array>
#include <chrono>

namespace foundry::fixes
{
    /// Monotonic menu timing and the active decoder state range.
    namespace
    {
        /// Source of elapsed time independent of the game's integer millisecond count.
        using Clock = std::chrono::steady_clock;

        /// Store of the whole milliseconds passed to Apt.
        ///
        /// @note The front end's update (0x124330), with the milliseconds of its step in EAX, as _ftol truncated
        ///       them from its clock's Delta: mov [esp+0xC], eax; mov al, [ebp+0x390F]. They go on to the Flash
        ///       player's tick at 0x124625.
        constexpr game::CodeSite MenuStep = { 0x00124351, "89 44 24 0C 8A 85 0F 39 00 00 84 C0" };

        /// Earliest FilmPlayer::State with a running decoder.
        constexpr std::uint32_t FirstDecodingState = 4;
        constexpr std::uint32_t LastPlayingState = 0x1C; ///< Final state in which the decoder can be stepped.

        /// Timestamp of the preceding update.
        ///
        /// @note The front end updates on the title's main thread only.
        Clock::time_point LastMenuStep = {};
        float MenuCarry = 0.f; ///< Sub-millisecond part preserved between updates.

        /// Supplies whole elapsed milliseconds with fractional carry and the game clock's stall limit.
        ///
        /// @param context MenuStep state with the pending integer delta in EAX.
        void StepMenus(bjit::hook::InstructionContext& context)
        {
            const Clock::time_point now = Clock::now();
            const float retail = FrameClock::GetRetailSeconds();
            const float seconds = LastMenuStep == Clock::time_point{} ? retail : std::chrono::duration<float>(now - LastMenuStep).count();
            LastMenuStep = now;
            MenuCarry += FrameClock::LimitSeconds(seconds, retail) * 1000.f;
            const auto milliseconds = static_cast<std::uint32_t>(MenuCarry);
            MenuCarry -= static_cast<float>(milliseconds);
            context.GetRegister(bjit::guest::Register::EAX) = milliseconds;
        }

        /// Uses the console's display interval and the game's current step while decoding.
        ///
        /// @param state Front-end state borrowed for the current film update.
        void TimeFilm(black::FrontEndState& state)
        {
            const black::FilmPlayer& player = state.Films;
            const black::Game* game = black::Game::Get();
            if (!game || !player.Movie || player.State < FirstDecodingState || player.State > LastPlayingState)
            {
                return;
            }
            black::FilmMovie* movie = player.Movie.Get();
            movie->FrameLength = FrameClock::GetRetailSeconds();
            movie->ClockStep = game->Timer.Delta;
        }
    }

    void TimeMenusInFrameTime(HookGroup& hooks)
    {
        constexpr std::array Sites = { MenuStep };
        if (game::Present(game::CodeSearch(*GetRunner().Machine), "the menus' timing", Sites))
        {
            hooks.HookInstruction(MenuStep.Address, &StepMenus);
        }
    }

    void TimeFilmsInFrameTime(FilmUpdate& films)
    {
        films.Add("the films' timing", &TimeFilm);
    }
}
