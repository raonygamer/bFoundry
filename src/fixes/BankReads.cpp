#include <foundry/fixes/BankReads.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/DiscJob.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <array>
#include <atomic>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::WaveFile;

        /// Async branch of the read method. ESI is the slot on both threads.
        constexpr game::CodeSite Request = { 0x000C57E1, "89 86 40 01 00 00 8B 86 48 01 00 00 89 4E 3C 89 56 38" };
        /// Load the service pointer, then store the buffer and length.
        constexpr game::CodeSite Arguments = { 0x000C57E7, "8B 86 48 01 00 00 89 4E 3C 89 56 38" };
        /// Wake the worker, which can also see a command while scanning its other slots.
        constexpr game::CodeSite Notify = { 0x000C57F3, "8B 88 14 01 00 00 51 E8 56 D5 F5 FF" };
        /// The final chunk or a short read wants to mark the slot ready.
        constexpr game::CodeSite Complete = { 0x000C5697, "C7 46 20 01 00 00 00 89 9E 40 01 00 00 5B 59 C2" };
        /// Clear the worker command. Its caller still has to advance the cursor.
        constexpr game::CodeSite Clear = { 0x000C569E, "89 9E 40 01 00 00 5B 59 C2 04 00 CC" };
        /// Both the length and destination stores have finished, before testing for another chunk.
        constexpr game::CodeSite Advanced = { 0x000CC5FD, "E9 82 00 00 00 8B 4E 40 8B 56 3C 8B" };

        /// @param context A read or worker instruction with the file in ESI.
        /// @return The same slot inspected by the loader's poll at 0xC216B.
        WaveFile& File(InstructionContext& context)
        {
            return *GPointer<WaveFile>(context.GetRegister(Register::ESI));
        }
    }

    void OrderBankReads(HookGroup& hooks)
    {
        constexpr std::array Sites = { Request, Arguments, Notify, Complete, Clear, Advanced };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "sound bank reads", Sites))
            return;

        hooks.HookInstruction(Request.Address, [](InstructionContext& context)
        {
            context.ContinueAt(Arguments.Address);
        });
        hooks.HookInstruction(Notify.Address, [](InstructionContext& context)
        {
            std::atomic_ref(File(context).Operation).store(WaveFile::Read, std::memory_order_release);
        });
        hooks.HookInstruction(Complete.Address, [](InstructionContext& context)
        {
            // Synchronous calls return directly to the caller at 0xC5811.
            if (File(context).Asynchronous)
                context.ContinueAt(Clear.Address);
        });
        hooks.HookInstruction(Advanced.Address, [](InstructionContext& context)
        {
            auto& file = File(context);
            if (file.Operation == 0)
                std::atomic_ref(file.State).store(WaveFile::Ready, std::memory_order_release);
        });
    }
}
