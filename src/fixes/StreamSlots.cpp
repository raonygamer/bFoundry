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
    /// Exclusive access to stream slots between disc completion and servicing.
    namespace
    {

        /// Start of the read completion interval.
        ///
        /// @note The disc thread finishing a read, the job in EDI: it loads the callback, calls it, then clears
        ///       the read flag and returns.
        constexpr game::CodeSite ReadCallback = {
            0x001F7F94,
            "8B 87 10 01 00 00 85 C0 89 97 30 01 00 00 5E 74 0D 8B 8F 14 01 00 00 51 57 FF D0 83 C4 08 C6 87 35 01 00 00 00 C3",
        };
        /// Return at the end of ReadCallback, after clearing the pending flag.
        constexpr game::CodeSite ReadDone = { ReadCallback.Address + 0x25, "C3" };
        /// Start of the close completion interval.
        ///
        /// @note The disc thread running a close, the job in ESI: it loads the callback, clears the open and
        ///       close flags, then calls it.
        constexpr game::CodeSite CloseCallback = {
            0x001FBC5F,
            "8B 86 10 01 00 00 85 C0 C6 86 36 01 00 00 00 C6 86 37 01 00 00 00 74 0D 8B 8E 14 01 00 00 51 56 FF D0 83 C4 08 5E",
        };
        /// Register restore following the callback in CloseCallback.
        constexpr game::CodeSite CloseDone = { CloseCallback.Address + 0x25, "5E" };

        std::mutex Streams; ///< Serializes stream service with the matching disc callback intervals.
        /// Whether this thread holds Streams from a callback's step to its end.
        thread_local bool Holding = false;

        /// Retains the stream lock across a callback only for a stream job.
        ///
        /// @param context State before the disc thread fetches its callback.
        /// @param job Register carrying the active job, EDI for a read or ESI for a close.
        void Enter(bjit::hook::InstructionContext& context, bjit::guest::Register job)
        {
            Streams.lock();
            const bjit::guest::Address callback = bjit::guest::ToPointer<black::DiscJob>(context.GetRegister(job))->Callback.GetAddress();
            if (callback == black::SoundStreams::Closed.GetAddress() || callback == black::SoundStreams::ReadFinished.GetAddress())
            {
                Holding = true;
                return;
            }
            Streams.unlock();
        }

        /// Ends this thread's callback interval if Enter retained the lock.
        void Leave(bjit::hook::InstructionContext&)
        {
            if (Holding)
            {
                Holding = false;
                Streams.unlock();
            }
        }
    }

    void ServiceStreamsInTurn(HookGroup& hooks)
    {
        constexpr std::array Sites = { ReadCallback, ReadDone, CloseCallback, CloseDone };
        if (!black::SoundStreams::Service || !black::SoundStreams::Closed || !black::SoundStreams::ReadFinished || !game::Present(game::CodeSearch(*GetRunner().Machine), "the sound streams' turns", Sites))
        {
            return;
        }
        // Neither side waits inside its turn: the servicer only reads names and posts jobs,
        // and the callbacks only clear the slot's states.
        hooks.HookFunction(black::SoundStreams::Service, [](GOriginal<void(std::uint32_t)>& original, std::uint32_t streams)
        {
            const std::lock_guard turn(Streams);
            original(streams);
        });
        hooks.HookInstruction(ReadCallback.Address, [](bjit::hook::InstructionContext& context)
        {
            Enter(context, bjit::guest::Register::EDI);
        });
        hooks.HookInstruction(ReadDone.Address, &Leave);
        hooks.HookInstruction(CloseCallback.Address, [](bjit::hook::InstructionContext& context)
        {
            Enter(context, bjit::guest::Register::ESI);
        });
        hooks.HookInstruction(CloseDone.Address, &Leave);
    }
}
