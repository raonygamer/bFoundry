#include <foundry/fixes/LevelLoad.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>

#include <chrono>
#include <thread>

namespace foundry::fixes
{
    namespace
    {
        using namespace std::chrono_literals;

        constexpr std::int32_t Loaded = 0x1C; ///< World::LoadState between loads.
        constexpr auto Budget = 12ms;         ///< Time a frame gives to the steps, leaving the loading screen above 60 frames a second.
        constexpr auto Pause = 50us;          ///< Wait between checks of a file still being read.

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

    void LoadLevelsWithoutFrames(HookGroup& hooks)
    {
        if (!hooks.HookFunction(black::World::Load, [](GOriginal<bool(GPointer<black::World>)>& original, GPointer<black::World> world)
        {
            const auto end = std::chrono::steady_clock::now() + Budget;
            while (!original(world))
            {
                if (world->LoadState == Loaded || std::chrono::steady_clock::now() >= end)
                {
                    return false;
                }
                ServiceStreams();
                std::this_thread::sleep_for(Pause);
            }
            return true;
        }))
        {
            Logger::Warn("fixes: level load steps disabled: World::load not found");
        }
    }
}
