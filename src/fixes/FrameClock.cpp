#include <foundry/fixes/FrameClock.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include <utility>

namespace foundry::fixes
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        // The clock's update, with the clock in ECX: mov eax, [ecx]; push esi; mov esi,
        // [black::GameTimer::frame]; cmp eax, esi.
        constexpr game::CodeSite UpdateTimer = { 0x000BE3F0, "8B 01 56 8B 35 ? ? ? ? 3B C6 74" };
        // Where it sets the steps' seconds from black::GameTimer::retailStep: movss xmm0, [0x2F3A38];
        // cvtsi2ss xmm1, [ecx+0x18].
        constexpr game::CodeSite RetailStep = { 0x000BE45B, "F3 0F 10 05 ? ? ? ? F3 0F 2A 49 18" };
        // Its end, with Time set: pop esi; ret.
        constexpr game::CodeSite TimerUpdated = { 0x000BE48A, "5E C3 CC CC CC CC 8A 41 28 84 C0 74" };

        // The time of a frame, measured once for each of the game's frames.
        struct Sample
        {
            std::uint32_t Frame = 0;
            float Seconds = 0.f;
        };

        // The clock an update started with, on the thread updating it.
        struct Update
        {
            black::GameTimer* Timer = nullptr;
            double Steps = 0.;
            float Time = 0.f;
        };

        std::atomic<Sample> s_Sample = {};
        std::mutex s_Measuring;
        Clock::time_point s_LastFrame = {};
        thread_local Update s_Update;

        void startUpdate(bjit::hook::InstructionContext& context)
        {
            auto* timer = bjit::guest::ToPointer<black::GameTimer>(context.GetRegister(bjit::guest::Register::ECX));
            s_Update = { timer, timer->steps(), timer->Time };
        }

        // The steps the update added take this frame's time rather than the console's.
        void finishUpdate(bjit::hook::InstructionContext&)
        {
            black::GameTimer* timer = std::exchange(s_Update.Timer, nullptr);
            if (!timer)
            {
                return;
            }
            const float step = FrameClock::seconds();
            timer->Delta = step / std::max(timer->Divisor, 1u);
            timer->Time = s_Update.Time + static_cast<float>((timer->steps() - s_Update.Steps) * step);
        }
    }

    bool FrameClock::install(HookGroup& hooks)
    {
        constexpr std::array Sites = { UpdateTimer, RetailStep, TimerUpdated };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the frame clock", Sites))
        {
            return false;
        }
        hooks.hookInstruction(UpdateTimer.Address, &startUpdate);
        hooks.hookInstruction(TimerUpdated.Address, &finishUpdate);
        return true;
    }

    float FrameClock::retailSeconds()
    {
        return *black::GameTimer::retailStep;
    }

    float FrameClock::seconds()
    {
        const std::uint32_t frame = *black::GameTimer::frame;
        Sample sample = s_Sample.load(std::memory_order_acquire);
        if (sample.Frame == frame && sample.Seconds > 0.f)
        {
            return sample.Seconds;
        }
        std::scoped_lock lock(s_Measuring);
        sample = s_Sample.load(std::memory_order_relaxed);
        if (sample.Frame != frame || sample.Seconds <= 0.f)
        {
            const Clock::time_point now = Clock::now();
            const float limit = retailSeconds();
            const float elapsed = s_LastFrame == Clock::time_point{} ? limit : std::chrono::duration<float>(now - s_LastFrame).count();
            sample = { frame, std::min(elapsed, limit) };
            s_LastFrame = now;
            s_Sample.store(sample, std::memory_order_release);
        }
        return sample.Seconds;
    }

    float FrameClock::share()
    {
        const float reference = retailSeconds();
        return reference > 0.f ? seconds() / reference : 1.f;
    }

    float FrameClock::wholeFrames(float wait, float rest)
    {
        const black::World* world = black::World::get();
        if (!world)
        {
            return wait;
        }
        const float step = retailSeconds() / std::max(world->Timer.Divisor, 1u);
        if (!(world->Timer.Delta < step) || step <= 0.f)
        {
            return wait;
        }
        int frames = 0;
        for (float left = wait; left > 0.f && frames < 4096; left -= step)
        {
            frames++;
        }
        return std::max(frames, 1) * step + rest;
    }
}
