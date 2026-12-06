#include <blackout/fixes/DiscJobs.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/Address.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>

#include <blackout/HookGroup.hpp>
#include <blackout/Padding.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace blackout::fixes
{
    namespace
    {
        // A job in the disc thread's table, at [0x2D45D8] + 0x13C for each job. The disc
        // thread's runner (0x1FBBB0) finds a pending flag set, then reads the job.
        struct DiscJob
        {
            Padding<0x8> Unknown0;
            // Set to 1 as a read is asked for.
            std::uint32_t ReadStarting;
            Padding<0x110 - 0xC> UnknownC;
            // A close's callback, called with the job and Argument (0x1FBC5F).
            bjit::Address Callback;
            bjit::Address Argument;
            // A read's destination, then its sizes and offset in bytes, as the sound streams
            // give them (0x147D4F).
            bjit::Address ReadBuffer;
            Padding<0x124 - 0x11C> Unknown11C;
            std::uint32_t ReadSize;
            std::uint32_t ReadOffset;
            std::uint32_t ReadLength;
            Padding<0x135 - 0x130> Unknown130;
            std::uint8_t ReadPending;
            std::uint8_t OpenPending;
            std::uint8_t ClosePending;
            // Cleared as a read is asked for.
            std::uint8_t ReadState;
        };

        static_assert(offsetof(DiscJob, ReadStarting) == 0x8);
        static_assert(offsetof(DiscJob, Callback) == 0x110 && offsetof(DiscJob, Argument) == 0x114 && offsetof(DiscJob, ReadBuffer) == 0x118);
        static_assert(offsetof(DiscJob, ReadSize) == 0x124 && offsetof(DiscJob, ReadOffset) == 0x128 && offsetof(DiscJob, ReadLength) == 0x12C);
        static_assert(offsetof(DiscJob, ReadPending) == 0x135 && offsetof(DiscJob, ClosePending) == 0x137 && offsetof(DiscJob, ReadState) == 0x138);

        // The sound streams' close callback.
        constexpr game::Address CloseStream = { 0x00141040 };

        // The sound streams closing a slot's file, the job in EDX and the streams in EDI:
        // mov [edx+0x137], al; mov dword [edx+0x110], 0x141040; mov [edx+0x114], edi.
        constexpr game::CodeSite StreamClose = { 0x00141160, "88 82 37 01 00 00 C7 82 10 01 00 00 ? ? ? ? 89 BA 14 01 00 00" };
        // The same in their update, the job in EAX, after its argument: mov byte
        // [eax+0x137], 1; mov dword [eax+0x110], 0x141040.
        constexpr game::CodeSite UpdateClose = { 0x00147C83, "C6 80 37 01 00 00 01 C7 80 10 01 00 00 ? ? ? ? 5D" };
        // The general close, the job in EAX, the callback in ECX and its argument in EDX:
        // mov byte [eax+0x137], 1; mov [eax+0x110], ecx; mov [eax+0x114], edx.
        constexpr game::CodeSite GeneralClose = { 0x001F36FC, "C6 80 37 01 00 00 01 89 88 10 01 00 00 89 90 14 01 00 00 C2 04 00" };
        // The sound streams' read, the job in EAX, after its size: mov byte [eax+0x135], 1,
        // then the state, the start, the buffer from EDI, the offset from ECX and the
        // length from EDX.
        constexpr game::CodeSite UpdateRead = {
            0x00147D74,
            "C6 80 35 01 00 00 01 C6 80 38 01 00 00 00 C7 40 08 01 00 00 00 89 B8 18 01 00 00 89 88 28 01 00 00 89 90 2C 01 00 00",
        };
        // The general read, the job in EAX, the size in EDX, and the buffer, the offset and
        // the length its stack arguments: mov [eax+0x135], cl, with ECX 1, then the fields.
        constexpr game::CodeSite GeneralRead = {
            0x001F36AD,
            "88 88 35 01 00 00 89 48 08 8B 4C 24 04 89 88 18 01 00 00 8B 4C 24 08 89 90 24 01 00 00 8B 54 24 0C "
            "C6 80 38 01 00 00 00 89 88 28 01 00 00 89 90 2C 01 00 00 C2 0C 00",
        };

        DiscJob& job(bjit::InstructionContext& context, bjit::Register reg)
        {
            return *bjit::toPointer<DiscJob>(context.registerValue(reg));
        }

        std::uint32_t argument(bjit::InstructionContext& context, std::uint32_t index)
        {
            return bjit::load<std::uint32_t>(context.registerValue(bjit::Register::ESP) + 4 * (index + 1));
        }

        // Each runs before the flag's store, and writes what the game writes after it, with
        // the same values. The host keeps a thread's stores in order, and the runner reads
        // the flag before the job, so it sees these with the flag.
        void postStreamClose(bjit::InstructionContext& context)
        {
            DiscJob& posted = job(context, bjit::Register::EDX);
            posted.Callback = CloseStream;
            posted.Argument = context.registerValue(bjit::Register::EDI);
        }

        void postUpdateClose(bjit::InstructionContext& context)
        {
            job(context, bjit::Register::EAX).Callback = CloseStream;
        }

        void postGeneralClose(bjit::InstructionContext& context)
        {
            DiscJob& posted = job(context, bjit::Register::EAX);
            posted.Callback = context.registerValue(bjit::Register::ECX);
            posted.Argument = context.registerValue(bjit::Register::EDX);
        }

        void postUpdateRead(bjit::InstructionContext& context)
        {
            DiscJob& posted = job(context, bjit::Register::EAX);
            posted.ReadState = 0;
            posted.ReadStarting = 1;
            posted.ReadBuffer = context.registerValue(bjit::Register::EDI);
            posted.ReadOffset = context.registerValue(bjit::Register::ECX);
            posted.ReadLength = context.registerValue(bjit::Register::EDX);
        }

        void postGeneralRead(bjit::InstructionContext& context)
        {
            DiscJob& posted = job(context, bjit::Register::EAX);
            posted.ReadStarting = 1;
            posted.ReadBuffer = argument(context, 0);
            posted.ReadSize = context.registerValue(bjit::Register::EDX);
            posted.ReadState = 0;
            posted.ReadOffset = argument(context, 1);
            posted.ReadLength = argument(context, 2);
        }
    }

    void postDiscJobsInOrder(HookGroup& hooks)
    {
        constexpr std::array sites = { StreamClose, UpdateClose, GeneralClose, UpdateRead, GeneralRead };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the disc jobs' order", sites))
        {
            return;
        }
        hooks.hookInstruction(StreamClose.Address, &postStreamClose);
        hooks.hookInstruction(UpdateClose.Address, &postUpdateClose);
        hooks.hookInstruction(GeneralClose.Address, &postGeneralClose);
        hooks.hookInstruction(UpdateRead.Address, &postUpdateRead);
        hooks.hookInstruction(GeneralRead.Address, &postGeneralRead);
    }
}
