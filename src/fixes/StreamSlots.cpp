#include <foundry/fixes/StreamSlots.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/black/DiscJob.hpp>

#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstdint>
#include <mutex>

namespace foundry::fixes
{
    namespace
    {

        // The disc thread finishing a read, the job in EDI: it loads the callback, calls it,
        // then clears the read flag and returns.
        constexpr game::CodeSite ReadCallback = {
            0x001F7F94,
            "8B 87 10 01 00 00 85 C0 89 97 30 01 00 00 5E 74 0D 8B 8F 14 01 00 00 51 57 FF D0 83 C4 08 C6 87 35 01 00 00 00 C3",
        };
        constexpr game::CodeSite ReadDone = { ReadCallback.Address + 0x25, "C3" };
        // The disc thread running a close, the job in ESI: it loads the callback, clears the
        // open and close flags, then calls it.
        constexpr game::CodeSite CloseCallback = {
            0x001FBC5F,
            "8B 86 10 01 00 00 85 C0 C6 86 36 01 00 00 00 C6 86 37 01 00 00 00 74 0D 8B 8E 14 01 00 00 51 56 FF D0 83 C4 08 5E",
        };
        constexpr game::CodeSite CloseDone = { CloseCallback.Address + 0x25, "5E" };

        std::mutex s_Streams;
        // Whether this thread holds s_Streams from a callback's step to its end.
        thread_local bool s_Holding = false;

        // Only the streams' callbacks are held to the servicer's turn: the other jobs'
        // run as the game runs them.
        void enter(bjit::hook::InstructionContext& context, bjit::guest::Register job)
        {
            s_Streams.lock();
            const bjit::guest::Address callback = bjit::guest::ToPointer<black::DiscJob>(context.GetRegister(job))->Callback.address();
            if (callback == black::SoundStreams::closed.address() || callback == black::SoundStreams::readFinished.address())
            {
                s_Holding = true;
                return;
            }
            s_Streams.unlock();
        }

        void leave(bjit::hook::InstructionContext&)
        {
            if (s_Holding)
            {
                s_Holding = false;
                s_Streams.unlock();
            }
        }
    }

    void serviceStreamsInTurn(HookGroup& hooks)
    {
        constexpr std::array Sites = { ReadCallback, ReadDone, CloseCallback, CloseDone };
        if (!black::SoundStreams::service || !black::SoundStreams::closed || !black::SoundStreams::readFinished || !game::present(game::CodeSearch(*runner().Recompiler), "the sound streams' turns", Sites))
        {
            return;
        }
        // Neither side waits inside its turn: the servicer only reads names and posts jobs,
        // and the callbacks only clear the slot's states.
        hooks.hookFunction(black::SoundStreams::service, [](GOriginal<void(std::uint32_t)>& original, std::uint32_t streams)
        {
            const std::lock_guard turn(s_Streams);
            original(streams);
        });
        hooks.hookInstruction(ReadCallback.Address, [](bjit::hook::InstructionContext& context)
        {
            enter(context, bjit::guest::Register::EDI);
        });
        hooks.hookInstruction(ReadDone.Address, &leave);
        hooks.hookInstruction(CloseCallback.Address, [](bjit::hook::InstructionContext& context)
        {
            enter(context, bjit::guest::Register::ESI);
        });
        hooks.hookInstruction(CloseDone.Address, &leave);
    }
}
