#include <foundry/fixes/DiscJobs.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/black/DiscJob.hpp>

#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <thread>

namespace foundry::fixes
{
    /// Store sites and early writes for disc job publication.
    namespace
    {
        using black::DiscJob;

        /// Sound stream close request before the callback and argument stores.
        ///
        /// @note The sound streams closing a slot's file, the job in EDX and the streams in EDI: mov [edx+0x137],
        ///       al; mov dword [edx+0x110], 0x141040; mov [edx+0x114], edi.
        constexpr game::CodeSite StreamClose = { 0x00141160, "88 82 37 01 00 00 C7 82 10 01 00 00 ? ? ? ? 89 BA 14 01 00 00" };
        /// Close requested by the stream update after writing its argument.
        ///
        /// @note The same in their update, the job in EAX, after its argument: mov byte [eax+0x137], 1; mov dword
        ///       [eax+0x110], 0x141040.
        constexpr game::CodeSite UpdateClose = { 0x00147C83, "C6 80 37 01 00 00 01 C7 80 10 01 00 00 ? ? ? ? 5D" };
        /// General file close request before its callback stores.
        ///
        /// @note The general close, the job in EAX, the callback in ECX and its argument in EDX: mov byte
        ///       [eax+0x137], 1; mov [eax+0x110], ecx; mov [eax+0x114], edx.
        constexpr game::CodeSite GeneralClose = { 0x001F36FC, "C6 80 37 01 00 00 01 89 88 10 01 00 00 89 90 14 01 00 00 C2 04 00" };
        /// Read requested by the stream update after writing the size.
        ///
        /// @note The sound streams' read, the job in EAX, after its size: mov byte [eax+0x135], 1, then the
        ///       state, the start, the buffer from EDI, the offset from ECX and the length from EDX.
        constexpr game::CodeSite UpdateRead = {
            0x00147D74,
            "C6 80 35 01 00 00 01 C6 80 38 01 00 00 00 C7 40 08 01 00 00 00 89 B8 18 01 00 00 89 88 28 01 00 00 89 90 2C 01 00 00",
        };
        /// General file read request before its parameter stores.
        ///
        /// @note The general read, the job in EAX, the size in EDX, and the buffer, the offset and the length its
        ///       stack arguments: mov [eax+0x135], cl, with ECX 1, then the fields.
        constexpr game::CodeSite GeneralRead = {
            0x001F36AD,
            "88 88 35 01 00 00 89 48 08 8B 4C 24 04 89 88 18 01 00 00 8B 4C 24 08 89 90 24 01 00 00 8B 54 24 0C "
            "C6 80 38 01 00 00 00 89 88 28 01 00 00 89 90 2C 01 00 00 C2 0C 00",
        };

        /// Wait after the disc thread's turn.
        ///
        /// @note EAX tells whether the runner (0x1FBBB0) found a job. The loop then resets the device's vertical
        ///       blank event and waits for it: mov eax, [0x27BFF8]; push esi; push esi; push 1.
        constexpr game::CodeSite TurnOver = { 0x001FBDBD, "A1 ? ? ? ? 56 56 6A 01 89 B0 C0 1D 00 00 6A 06 05 BC 1D 00 00 50 FF D7 EB B8" };
        /// Top of the disc thread's loop.
        constexpr game::CodeSite NextTurn = { 0x001FBD90, "8B 0D ? ? ? ? 8B 81 E8 0D 00 00 3B C6 74 18" };

        constexpr auto Nap = std::chrono::microseconds(500); ///< Pause between checks soon after a job.
        constexpr std::uint32_t Alertness = 20;              ///< Checks made after the last job before waiting for the display.

        /// Starts the next turn at once after a job, and soon after it while more are likely.
        ///
        /// @note A load posts each job as the last one ends. Once none follows, the loop waits in the kernel as
        ///       before, so an idle thread costs nothing and stops with the title.
        /// @param context TurnOver state with the runner's answer in EAX.
        void StartNextTurn(bjit::hook::InstructionContext& context)
        {
            thread_local std::uint32_t checks = 0;
            if (context.GetRegister(bjit::guest::Register::EAX) != 0)
            {
                checks = Alertness;
            }
            else if (checks == 0)
            {
                return;
            }
            else
            {
                checks--;
                std::this_thread::sleep_for(Nap);
            }
            context.ContinueAt(NextTurn.Address);
        }

        /// Resolves a live job from the register used at a posting site.
        ///
        /// @param context State before the pending flag store.
        /// @param reg Register carrying the job address.
        /// @return The disc thread's table entry in guest memory.
        DiscJob& Job(bjit::hook::InstructionContext& context, bjit::guest::Register reg)
        {
            return *bjit::guest::ToPointer<DiscJob>(context.GetRegister(reg));
        }

        /// Reads a stack argument above the return address.
        ///
        /// @param context General read call at the flag store.
        /// @param index Zero-based argument position.
        /// @return The corresponding 32-bit guest word.
        std::uint32_t Argument(bjit::hook::InstructionContext& context, std::uint32_t index)
        {
            return bjit::guest::Load<std::uint32_t>(context.GetRegister(bjit::guest::Register::ESP) + 4 * (index + 1));
        }

        /// Writes the stream callback and its argument before posting the close.
        ///
        /// @note Each runs before the flag's store, and writes what the game writes after it, with the same
        ///       values. The host keeps a thread's stores in order, and the runner reads the flag before the job,
        ///       so it sees these with the flag.
        /// @param context StreamClose state with the job in EDX and streams in EDI.
        void PostStreamClose(bjit::hook::InstructionContext& context)
        {
            DiscJob& posted = Job(context, bjit::guest::Register::EDX);
            posted.Callback = GPointer<void>(black::SoundStreams::Closed.GetAddress());
            posted.Argument = GPointer<void>(context.GetRegister(bjit::guest::Register::EDI));
        }

        /// Supplies the close callback before the update publishes its flag.
        ///
        /// @param context UpdateClose state with the job in EAX and argument already set.
        void PostUpdateClose(bjit::hook::InstructionContext& context)
        {
            Job(context, bjit::guest::Register::EAX).Callback = GPointer<void>(black::SoundStreams::Closed.GetAddress());
        }

        /// Publishes the caller's callback and argument ahead of the flag.
        ///
        /// @param context GeneralClose state with job in EAX, callback in ECX and argument in EDX.
        void PostGeneralClose(bjit::hook::InstructionContext& context)
        {
            DiscJob& posted = Job(context, bjit::guest::Register::EAX);
            posted.Callback = GPointer<void>(context.GetRegister(bjit::guest::Register::ECX));
            posted.Argument = GPointer<void>(context.GetRegister(bjit::guest::Register::EDX));
        }

        /// Initializes the read state, buffer and range before posting the request.
        ///
        /// @param context UpdateRead state with size already written and buffer, offset and length in EDI, ECX
        ///        and EDX.
        void PostUpdateRead(bjit::hook::InstructionContext& context)
        {
            DiscJob& posted = Job(context, bjit::guest::Register::EAX);
            posted.ReadState = 0;
            posted.ReadStarting = 1;
            posted.ReadBuffer = GPointer<std::byte>(context.GetRegister(bjit::guest::Register::EDI));
            posted.ReadOffset = context.GetRegister(bjit::guest::Register::ECX);
            posted.ReadLength = context.GetRegister(bjit::guest::Register::EDX);
        }

        /// Initializes every read field before the general pending store.
        ///
        /// @param context GeneralRead state with job in EAX, size in EDX and remaining arguments on the stack.
        void PostGeneralRead(bjit::hook::InstructionContext& context)
        {
            DiscJob& posted = Job(context, bjit::guest::Register::EAX);
            posted.ReadStarting = 1;
            posted.ReadBuffer = GPointer<std::byte>(Argument(context, 0));
            posted.ReadSize = context.GetRegister(bjit::guest::Register::EDX);
            posted.ReadState = 0;
            posted.ReadOffset = Argument(context, 1);
            posted.ReadLength = Argument(context, 2);
        }
    }

    void PostDiscJobsInOrder(HookGroup& hooks)
    {
        constexpr std::array Sites = { StreamClose, UpdateClose, GeneralClose, UpdateRead, GeneralRead };
        if (!black::SoundStreams::Closed || !game::Present(game::CodeSearch(*GetRunner().Machine), "the disc jobs' order", Sites))
        {
            return;
        }
        hooks.HookInstruction(StreamClose.Address, &PostStreamClose);
        hooks.HookInstruction(UpdateClose.Address, &PostUpdateClose);
        hooks.HookInstruction(GeneralClose.Address, &PostGeneralClose);
        hooks.HookInstruction(UpdateRead.Address, &PostUpdateRead);
        hooks.HookInstruction(GeneralRead.Address, &PostGeneralRead);
    }

    void RunDiscJobsBackToBack(HookGroup& hooks)
    {
        constexpr std::array Sites = { NextTurn, TurnOver };
        if (game::Present(game::CodeSearch(*GetRunner().Machine), "the disc thread's turns", Sites))
        {
            hooks.HookInstruction(TurnOver.Address, &StartNextTurn);
        }
    }
}
