#include <blackout/fixes/StreamSlots.hpp>

#include <blackout/fixes/DiscJobLayout.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/Address.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/HookGroup.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <cstdint>
#include <mutex>

namespace blackout::fixes
{
    namespace
    {
        // The sound streams' callbacks: a close's clears the slot's open and closing states,
        // a read's its reading state.
        constexpr game::Address CloseStream = { 0x00141040 };
        constexpr game::Address FinishRead = { 0x00141090 };

        // The servicer, with the streams in its one argument: sub esp, 0x118; push ebp;
        // mov ebp, [esp+0x120]; mov eax, [ebp+0x2C0].
        constexpr game::CodeSite Servicer = { 0x00147900, "81 EC 18 01 00 00 55 8B AC 24 20 01 00 00 8B 85 C0 02 00 00" };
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
        void enter(bjit::InstructionContext& context, bjit::Register job)
        {
            s_Streams.lock();
            const bjit::Address callback = bjit::toPointer<layout::DiscJob>(context.registerValue(job))->Callback;
            if (callback == bjit::Address{ CloseStream } || callback == bjit::Address{ FinishRead })
            {
                s_Holding = true;
                return;
            }
            s_Streams.unlock();
        }

        void leave(bjit::InstructionContext&)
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
        constexpr std::array sites = { Servicer, ReadCallback, ReadDone, CloseCallback, CloseDone };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the sound streams' turns", sites))
        {
            return;
        }
        // Neither side waits inside its turn: the servicer only reads names and posts jobs,
        // and the callbacks only clear the slot's states.
        hooks.hookFunction(GFunction<void(std::uint32_t)>(Servicer.Address), [](GOriginal<void(std::uint32_t)>& original, std::uint32_t streams)
        {
            const std::lock_guard turn(s_Streams);
            original(streams);
        }, bjit::CallingConvention::Stdcall);
        hooks.hookInstruction(ReadCallback.Address, [](bjit::InstructionContext& context)
        {
            enter(context, bjit::Register::EDI);
        });
        hooks.hookInstruction(ReadDone.Address, &leave);
        hooks.hookInstruction(CloseCallback.Address, [](bjit::InstructionContext& context)
        {
            enter(context, bjit::Register::ESI);
        });
        hooks.hookInstruction(CloseDone.Address, &leave);
    }
}
