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
    namespace
    {
        using black::ProfileManager;

        // Shows a message, the manager in ESI: xor ecx, ecx; cmp edx, ecx. Where it has set
        // the hold to 3.2 seconds, or none: mov dword [esi+0x500], -1.
        constexpr game::CodeSite ShowMessage = { 0x001F3140, "33 C9 3B D1 8D 46 3A 66 89 08 66 89" };
        constexpr game::CodeSite MessageShown = { 0x001F3178, "C7 86 00 05 00 00 FF FF FF FF C6 86" };
        // Starts the manager's work, such as a save, the manager in EDI: push esi;
        // lea esi, [edi+0x588].
        constexpr game::CodeSite StartWork = { 0x001FB560, "56 8D B7 88 05 00 00 6A 00 33 C0 8B" };
        // Whether the message's hold is over, the manager in EAX, the answer in AL; the
        // answer's end, with AL 1: pop esi; ret.
        constexpr game::CodeSite HoldExpired = { 0x001FE1D0, "56 8B F0 F3 0F 10 86 04 05 00 00 0F" };
        constexpr game::CodeSite HoldAnswered = { 0x001FE255, "5E C3 CC CC CC CC CC CC CC CC CC C6" };

        constexpr float HoldSeconds = 1.f;

        // The manager whose work runs, until it shows its next message.
        std::atomic<bjit::guest::Address> s_Working = 0;
        // Whether the hold must not end yet, from its start to its answer.
        thread_local bool s_KeepHolding = false;

        void showMessage(bjit::hook::InstructionContext& context)
        {
            bjit::guest::Address manager = context.GetRegister(bjit::guest::Register::ESI);
            s_Working.compare_exchange_strong(manager, 0);
        }

        void messageShown(bjit::hook::InstructionContext& context)
        {
            auto* manager = bjit::guest::ToPointer<ProfileManager>(context.GetRegister(bjit::guest::Register::ESI));
            if (manager->SecondsLeft > 0.f)
            {
                manager->SecondsLeft = HoldSeconds;
            }
        }

        void startWork(bjit::hook::InstructionContext& context)
        {
            s_Working.store(context.GetRegister(bjit::guest::Register::EDI));
        }

        void checkHold(bjit::hook::InstructionContext& context)
        {
            const bjit::guest::Address address = context.GetRegister(bjit::guest::Register::EAX);
            const auto* manager = bjit::guest::ToPointer<const ProfileManager>(address);
            s_KeepHolding = address && address == s_Working.load() && manager->SecondsLeft <= 0.f && manager->State != ProfileManager::Work::Done &&
                            manager->State != ProfileManager::Work::Failed;
        }

        void answerHold(bjit::hook::InstructionContext& context)
        {
            if (std::exchange(s_KeepHolding, false))
            {
                context.GetRegister(bjit::guest::Register::EAX) &= ~std::uint32_t{ 0xFF };
            }
        }
    }

    void shortenProfileMessages(HookGroup& hooks)
    {
        constexpr std::array Sites = { ShowMessage, MessageShown, StartWork, HoldExpired, HoldAnswered };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "profile messages' hold", Sites))
        {
            return;
        }
        hooks.hookInstruction(ShowMessage.Address, &showMessage);
        hooks.hookInstruction(MessageShown.Address, &messageShown);
        hooks.hookInstruction(StartWork.Address, &startWork);
        hooks.hookInstruction(HoldExpired.Address, &checkHold);
        hooks.hookInstruction(HoldAnswered.Address, &answerHold);
    }
}
