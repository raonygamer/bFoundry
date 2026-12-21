#include <foundry/fixes/LevelLoad.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>

#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <bjit/guest/Memory.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <thread>

namespace foundry::fixes
{
    namespace
    {
        using namespace std::chrono_literals;

        constexpr std::int32_t Loaded = 0x1C;    ///< World::LoadState between loads.
        using Clock = std::chrono::steady_clock; ///< Time between calls to the level loader.

        Clock::time_point Previous = {}; ///< Start of the preceding load step batch on the title thread.

        /// Both loading screen draws reset the device's VerticalBlankEvent and call KeWaitForSingleObject.
        constexpr std::string_view WaitCode = "A1 ? ? ? ? 6A 00 6A 00 6A 01 C7 80 C0 1D 00 00 00 00 00 00 6A 06 05 BC 1D 00 00 50 FF 15 ? ? ? ? 5F 59 C2 04 00";
        /// Two draw paths used while changing levels.
        constexpr std::array LoadingWaits = { game::CodeSite{ GAddress{ 0x0020B983 }, WaitCode }, game::CodeSite{ GAddress{ 0x0020BA03 }, WaitCode } };
        constexpr auto Epilogue = 0x23;  ///< pop edi, pop ecx, ret 4 after the wait.
        constexpr auto ReturnOffset = 8; ///< Saved EDI and the local word above the return address.

        /// Only the main frame loop already waits on the presentation limit.
        ///
        /// @note The separate loop calling the second draw at 0xE1A96 still needs its own wait.
        constexpr std::array FrameReturns = { GAddress{ 0x0020F76F }, GAddress{ 0x0020F777 }, GAddress{ 0x0020F7DF } };

        /// @param interval Time since the previous loading frame began.
        /// @return Half a frame for loading, with a minimum batch for fast displays and a ceiling after stalls.
        constexpr auto LoadBudget(Clock::duration interval)
        {
            return std::clamp(interval / 2, Clock::duration(2ms), Clock::duration(12ms));
        }

        static_assert(LoadBudget(1ms) == 2ms && LoadBudget(8ms) == 4ms && LoadBudget(33ms) == 12ms);

        constexpr auto Pause = 50us; ///< Wait between checks of a file still being read.

        /// Posts and finishes the sound streams' reads, as the game does once a frame after the step.
        void ServiceStreams()
        {
            const auto* system = black::SoundSystem::Get();
            if (system && system->Streams && black::SoundStreams::Service)
            {
                black::SoundStreams::Service(system->Streams.GetAddress());
            }
        }
    }

    void PaceLoadingScreens(HookGroup& hooks)
    {
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "loading screen timing", LoadingWaits))
            return;

        for (const auto& site : LoadingWaits)
        {
            hooks.HookInstruction(site.Address, [resume = site.Address + Epilogue](bjit::hook::InstructionContext& context)
            {
                const auto stack = context.GetRegister(bjit::guest::Register::ESP);
                const auto caller = bjit::guest::Load<bjit::guest::Address>(stack + ReturnOffset);
                for (const auto address : FrameReturns)
                {
                    if (caller == address)
                    {
                        context.GetRegister(bjit::guest::Register::EAX) = 0;
                        context.ContinueAt(resume);
                        return;
                    }
                }
            });
        }
    }

    void LoadLevelsWithoutFrames(HookGroup& hooks)
    {
        if (!hooks.HookFunction(black::World::Load, [](GOriginal<bool(GPointer<black::World>)>& original, GPointer<black::World> world)
        {
            const auto start = Clock::now();
            const auto end = start + LoadBudget(start - Previous);
            Previous = start;
            auto state = world->LoadState;
            while (!original(world))
            {
                if (world->LoadState == Loaded || Clock::now() >= end)
                {
                    return false;
                }
                ServiceStreams();
                // A changed state has more work ready. Back off only when polling the same step.
                if (world->LoadState == state)
                    std::this_thread::sleep_for(Pause);
                state = world->LoadState;
            }
            return true;
        }))
        {
            Logger::Warn("fixes: level load steps disabled: World::load not found");
        }
    }
}
