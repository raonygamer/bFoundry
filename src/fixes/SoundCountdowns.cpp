#include <foundry/fixes/SoundCountdowns.hpp>

#include <foundry/Runner.hpp>
#include <foundry/fixes/FrameClock.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <array>
#include <atomic>

namespace foundry::fixes
{
    namespace
    {
        // The sound update (0x14B4F0), once it has serviced the mixer: xor eax, eax, to
        // count down the delays at 0x2AB27C.
        constexpr game::CodeSite CountDown = { 0x0014B4F5, "33 C0 EB 07 8D A4 24 00 00 00 00 8B" };
        // Each delay's step, the next delay in EAX: dec ecx; mov [eax+0x2AB27C], ecx.
        constexpr game::CodeSite StepDelay = { 0x0014B50A, "49 89 88 ? ? ? ? 83 C0 04 83 F8" };
        // The four byte delays after them: dec al; mov [delay], al.
        constexpr std::array<game::CodeSite, 4> StepByteDelays = { {
            { 0x0014B522, "FE C8 A2 ? ? ? ? A0 ? ? ? ? 84 C0" },
            { 0x0014B532, "FE C8 A2 ? ? ? ? A0 ? ? ? ? 84 C0" },
            { 0x0014B542, "FE C8 A2 ? ? ? ? A0 ? ? ? ? 84 C0" },
            { 0x0014B552, "FE C8 A2 ? ? ? ? C3 CC" },
        } };

        FrameCounter s_Frames;
        std::atomic<bool> s_Counting = true;

        void startCount(bjit::hook::InstructionContext&)
        {
            s_Counting.store(s_Frames.advance(), std::memory_order_relaxed);
        }

        // Between console frames, the delays stay as they were. The flags the decrement
        // leaves are set again before they are read.
        void holdDelay(bjit::hook::InstructionContext& context)
        {
            if (!s_Counting.load(std::memory_order_relaxed))
            {
                context.Skip();
            }
        }
    }

    void countSoundsInConsoleFrames(HookGroup& hooks)
    {
        constexpr std::array Sites = { CountDown, StepDelay, StepByteDelays[0], StepByteDelays[1], StepByteDelays[2], StepByteDelays[3] };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the sounds' delays", Sites))
        {
            return;
        }
        hooks.hookInstruction(CountDown.Address, &startCount);
        hooks.hookInstruction(StepDelay.Address, &holdDelay);
        for (const game::CodeSite& site : StepByteDelays)
        {
            hooks.hookInstruction(site.Address, &holdDelay);
        }
    }
}
