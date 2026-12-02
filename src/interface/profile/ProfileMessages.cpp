#include "ProfileMessages.hpp"
#include "i18n/game/RetailText.hpp"
#include <atomic>
#include <blackout/Context.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace presentation
{
    namespace
    {
        // US profile manager. The work dispatcher at 0x1F6F60 writes its terminal states.
        struct ProfileManager
        {
            static constexpr std::uint32_t ShowMessage = 0x1F3140, StartWork = 0x1FB560, HoldExpired = 0x1FE1D0;
            static constexpr std::uint32_t SaveName = 0x7D0DDAB7;
            enum class State : std::uint32_t
            {
                Done = 0x1F,
                Failed = 0x20
            };
            blackout::Padding<0x34> BeforeWork;
            State Work;
            blackout::Padding<0x504 - 0x38> BeforeHold;
            float SecondsLeft;
        };

        static_assert(offsetof(ProfileManager, Work) == 0x34 && offsetof(ProfileManager, SecondsLeft) == 0x504);
        std::atomic<std::uint32_t> s_WorkOwner{};
        blackout::GuestFunction s_Show{}, s_Start{}, s_Expired{};

        void show(X86Context* cpu, std::uint8_t* base)
        {
            const blackout::GPointer<ProfileManager> manager(cpu->esi);
            auto previous = manager.address();
            s_WorkOwner.compare_exchange_strong(previous, 0);
            s_Show(cpu, base);
            if (manager->SecondsLeft > 0.f)
                manager->SecondsLeft = 1.f;
        }

        void startWork(X86Context* cpu, std::uint8_t* base)
        {
            s_WorkOwner.store(cpu->edi);
            s_Start(cpu, base);
        }

        void expired(X86Context* cpu, std::uint8_t* base)
        {
            const blackout::GPointer<const ProfileManager> manager(cpu->eax);
            if (manager.address() == s_WorkOwner.load() && manager && manager->SecondsLeft <= 0.f &&
                manager->Work != ProfileManager::State::Done && manager->Work != ProfileManager::State::Failed)
            {
                cpu->eax = 0;
                cpu->esp += sizeof(std::uint32_t);
                return;
            }
            s_Expired(cpu, base);
        }
    }

    bool ProfileMessages::start(const blackout::ModAPI& api)
    {
        s_WorkOwner.store(0);
        return localization::RetailText::instance().bindLiteral(ProfileManager::SaveName, "Profile") &&
               api.registerHook(ProfileManager::ShowMessage, show, &s_Show) &&
               api.registerHook(ProfileManager::StartWork, startWork, &s_Start) &&
               api.registerHook(ProfileManager::HoldExpired, expired, &s_Expired);
    }
}
