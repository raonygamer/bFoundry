#include <foundry/fixes/ProfileMessages.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Profile.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace foundry::fixes
{
    /// Profile manager state and the paired message expiry checks.
    namespace
    {
        using black::ProfileManager;

        /// Entry where the manager begins another message.
        ///
        /// @note Shows a message, the manager in ESI: xor ecx, ecx; cmp edx, ecx. Where it has set the hold to
        ///       3.2 seconds, or none: mov dword [esi+0x500], -1.
        constexpr game::CodeSite ShowMessage = { 0x001F3140, "33 C9 3B D1 8D 46 3A 66 89 08 66 89" };
        /// Point where the initial hold is known.
        ///
        /// @note The store of -1 at ESI+0x500 follows the hold selection.
        constexpr game::CodeSite MessageShown = { 0x001F3178, "C7 86 00 05 00 00 FF FF FF FF C6 86" };
        /// Entry of a save or other profile operation.
        ///
        /// @note Starts the manager's work, such as a save, the manager in EDI: push esi; lea esi, [edi+0x588].
        constexpr game::CodeSite StartWork = { 0x001FB560, "56 8D B7 88 05 00 00 6A 00 33 C0 8B" };
        /// Start of the message expiry test.
        ///
        /// @note Whether the message's hold is over, the manager in EAX, the answer in AL; the answer's end, with
        ///       AL 1: pop esi; ret.
        constexpr game::CodeSite HoldExpired = { 0x001FE1D0, "56 8B F0 F3 0F 10 86 04 05 00 00 0F" };
        /// Exit where the game's positive result can be overridden.
        ///
        /// @note AL holds one before pop esi and ret.
        constexpr game::CodeSite HoldAnswered = { 0x001FE255, "5E C3 CC CC CC CC CC CC CC CC CC C6" };

        constexpr float HoldSeconds = 1.f; ///< Replacement delay for messages originally shown with a timer.

        /// The manager whose work runs, until it shows its next message.
        std::atomic<bjit::guest::Address> Working = 0;
        /// Whether the hold must not end yet, from its start to its answer.
        thread_local bool KeepHolding = false;

        /// Clears the recorded operation only if this manager starts another message.
        ///
        /// @param context ShowMessage state with the manager in ESI.
        void OnShowMessage(bjit::hook::InstructionContext& context)
        {
            bjit::guest::Address manager = context.GetRegister(bjit::guest::Register::ESI);
            Working.compare_exchange_strong(manager, 0);
        }

        /// Shortens positive holds while preserving untimed messages.
        ///
        /// @param context MessageShown state with the manager in ESI.
        void OnMessageShown(bjit::hook::InstructionContext& context)
        {
            auto* manager = bjit::guest::ToPointer<ProfileManager>(context.GetRegister(bjit::guest::Register::ESI));
            if (manager->SecondsLeft > 0.f)
            {
                manager->SecondsLeft = HoldSeconds;
            }
        }

        /// Records the manager whose pending operation can extend the message.
        ///
        /// @param context StartWork state with the manager in EDI.
        void OnStartWork(bjit::hook::InstructionContext& context)
        {
            Working.store(context.GetRegister(bjit::guest::Register::EDI));
        }

        /// Remembers whether elapsed time must be ignored because the active operation is still running.
        ///
        /// @param context HoldExpired state with the manager in EAX.
        void CheckHold(bjit::hook::InstructionContext& context)
        {
            const bjit::guest::Address address = context.GetRegister(bjit::guest::Register::EAX);
            const auto* manager = bjit::guest::ToPointer<const ProfileManager>(address);
            KeepHolding = address && address == Working.load() && manager->SecondsLeft <= 0.f && manager->State != ProfileManager::Work::Done &&
                          manager->State != ProfileManager::Work::Failed;
        }

        /// Clears the low result byte for this thread's deferred expiry and consumes the decision.
        ///
        /// @param context HoldAnswered state with the Boolean answer in AL.
        void AnswerHold(bjit::hook::InstructionContext& context)
        {
            if (std::exchange(KeepHolding, false))
            {
                context.GetRegister(bjit::guest::Register::EAX) &= ~std::uint32_t{ 0xFF };
            }
        }
    }

    void ShortenProfileMessages(HookGroup& hooks)
    {
        constexpr std::array Sites = { ShowMessage, MessageShown, StartWork, HoldExpired, HoldAnswered };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "profile messages' hold", Sites))
        {
            return;
        }
        hooks.HookInstruction(ShowMessage.Address, &OnShowMessage);
        hooks.HookInstruction(MessageShown.Address, &OnMessageShown);
        hooks.HookInstruction(StartWork.Address, &OnStartWork);
        hooks.HookInstruction(HoldExpired.Address, &CheckHold);
        hooks.HookInstruction(HoldAnswered.Address, &AnswerHold);
    }
}
