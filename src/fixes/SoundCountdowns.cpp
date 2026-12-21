#include <foundry/fixes/SoundCountdowns.hpp>

#include <foundry/Runner.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <array>
#include <cstdint>

namespace foundry::fixes
{
    /// Sound update sites sharing one console-frame counter.
    namespace
    {
        /// Start of the delay sweep after mixer service.
        ///
        /// @note The sound update (0x14B4F0), once it has serviced the mixer: xor eax, eax, to count down the
        ///       delays at 0x2AB27C.
        constexpr game::CodeSite CountDown = { 0x0014B4F5, "33 C0 EB 07 8D A4 24 00 00 00 00 8B" };
        /// Word-sized countdown for the current delay.
        ///
        /// @note Each delay's step, the next delay in EAX: dec ecx; mov [eax+0x2AB27C], ecx.
        constexpr game::CodeSite StepDelay = { 0x0014B50A, "49 89 88 ? ? ? ? 83 C0 04 83 F8" };
        /// Decrements of the four additional byte counters.
        ///
        /// @note The four byte delays after them: dec al; mov [delay], al.
        constexpr std::array<game::CodeSite, 4> StepByteDelays = { {
            { 0x0014B522, "FE C8 A2 ? ? ? ? A0 ? ? ? ? 84 C0" },
            { 0x0014B532, "FE C8 A2 ? ? ? ? A0 ? ? ? ? 84 C0" },
            { 0x0014B542, "FE C8 A2 ? ? ? ? A0 ? ? ? ? 84 C0" },
            { 0x0014B552, "FE C8 A2 ? ? ? ? C3 CC" },
        } };

        FrameCounter Frames;                 ///< Accumulated portion of a console update.
        thread_local std::uint8_t Ticks = 1; ///< Whole intervals shared by the decrements in this sweep.

        /// Samples the elapsed tick count once after servicing the mixer.
        void StartCount(bjit::hook::InstructionContext&)
        {
            Ticks = Frames.Advance();
        }

        /// @tparam Byte Selects AL for the byte delays or ECX for the word delays.
        /// @param context State at DEC, before the title stores the result and replaces the flags.
        template <bool Byte>
        void StepCountdown(bjit::hook::InstructionContext& context)
        {
            if (Ticks == 1)
                return;
            context.Skip();
            if (Ticks == 0)
                return;
            if constexpr (Byte)
            {
                auto& value = context.GetRegister(bjit::guest::Register::EAX);
                value = (value & ~0xFFu) | FrameCounter::Remaining(value & 0xFFu, Ticks);
            }
            else
            {
                auto& value = context.GetRegister(bjit::guest::Register::ECX);
                value = FrameCounter::Remaining(value, Ticks);
            }
        }
    }

    void CountSoundsInConsoleFrames(HookGroup& hooks)
    {
        constexpr std::array Sites = { CountDown, StepDelay, StepByteDelays[0], StepByteDelays[1], StepByteDelays[2], StepByteDelays[3] };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "the sounds' delays", Sites))
        {
            return;
        }
        hooks.HookInstruction(CountDown.Address, &StartCount);
        hooks.HookInstruction(StepDelay.Address, &StepCountdown<false>);
        for (const game::CodeSite& site : StepByteDelays)
        {
            hooks.HookInstruction(site.Address, &StepCountdown<true>);
        }
    }
}
