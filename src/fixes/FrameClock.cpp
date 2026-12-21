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
    /// Timer update boundaries and frame duration shared by title threads.
    namespace
    {
        /// Monotonic source of elapsed frame time.
        using Clock = std::chrono::steady_clock;

        /// Entry where the original step count and time are captured.
        ///
        /// @note The clock's update, with the clock in ECX: mov eax, [ecx]; push esi; mov esi,
        ///       [black::GameTimer::frame]; cmp eax, esi.
        constexpr game::CodeSite UpdateTimer = { 0x000BE3F0, "8B 01 56 8B 35 ? ? ? ? 3B C6 74" };
        /// Load identifying the expected step calculation.
        ///
        /// @note Where it sets the steps' seconds from black::GameTimer::RetailStep: movss xmm0, [0x2F3A38];
        ///       cvtsi2ss xmm1, [ecx+0x18].
        constexpr game::CodeSite RetailStep = { 0x000BE45B, "F3 0F 10 05 ? ? ? ? F3 0F 2A 49 18" };
        /// Return after the game has advanced its timer.
        ///
        /// @note Its end, with Time set: pop esi; ret.
        constexpr game::CodeSite TimerUpdated = { 0x000BE48A, "5E C3 CC CC CC CC 8A 41 28 84 C0 74" };

        /// The time of a frame, measured once for each of the game's frames.
        struct Sample
        {
            std::uint32_t Frame = 0; ///< Game presentation number identifying this measurement.
            float Seconds = -1.f;    ///< Capped duration assigned to the frame, negative before the first.
        };

        /// The clock an update started with, on the thread updating it.
        struct Update
        {
            black::GameTimer* Timer = nullptr; ///< Borrowed timer between entry and return.
            double Steps = 0.;                 ///< Fractional step count before the game advances it.
            float Time = 0.f;                  ///< Accumulated seconds at update entry.
        };

        std::atomic<Sample> LastSample = {};  ///< Frame number and duration published together for other threads.
        std::atomic<float> ChosenStep = -1.f; ///< Duration SetStep gives each frame, negative while frames are measured.
        std::mutex Measuring;                 ///< Serializes sampling when a frame has no published duration.
        Clock::time_point LastFrame = {};     ///< Monotonic timestamp of the previous sample under Measuring.
        thread_local Update PendingUpdate;    ///< Per-thread baseline consumed at the timer return.

        /// Saves the pre-update timer values for this thread.
        ///
        /// @param context Timer entry with its game object in ECX.
        void StartUpdate(bjit::hook::InstructionContext& context)
        {
            auto* timer = bjit::guest::ToPointer<black::GameTimer>(context.GetRegister(bjit::guest::Register::ECX));
            PendingUpdate = { timer, timer->GetSteps(), timer->Time };
        }

        /// Converts the added steps to elapsed seconds and writes the subdivided delta, ignoring an unpaired
        /// return.
        void FinishUpdate(bjit::hook::InstructionContext&)
        {
            black::GameTimer* timer = std::exchange(PendingUpdate.Timer, nullptr);
            if (!timer)
            {
                return;
            }
            const float step = FrameClock::GetSeconds();
            timer->Delta = step / std::max(timer->Divisor, 1u);
            timer->Time = PendingUpdate.Time + static_cast<float>((timer->GetSteps() - PendingUpdate.Steps) * step);
        }
    }

    bool FrameClock::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { UpdateTimer, RetailStep, TimerUpdated };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "the frame clock", Sites))
        {
            return false;
        }
        hooks.HookInstruction(UpdateTimer.Address, &StartUpdate);
        hooks.HookInstruction(TimerUpdated.Address, &FinishUpdate);
        return true;
    }

    float FrameClock::GetRetailSeconds()
    {
        return *black::GameTimer::RetailStep;
    }

    float FrameClock::GetSeconds()
    {
        const std::uint32_t frame = *black::GameTimer::Frame;
        Sample sample = LastSample.load(std::memory_order_acquire);
        if (sample.Frame == frame && sample.Seconds >= 0.f)
        {
            return sample.Seconds;
        }
        std::scoped_lock lock(Measuring);
        sample = LastSample.load(std::memory_order_relaxed);
        if (sample.Frame != frame || sample.Seconds < 0.f)
        {
            const Clock::time_point now = Clock::now();
            const float retail = GetRetailSeconds();
            const float elapsed = LastFrame == Clock::time_point{} ? retail : std::chrono::duration<float>(now - LastFrame).count();
            const float chosen = ChosenStep.load(std::memory_order_relaxed);
            sample = { frame, LimitSeconds(chosen < 0.f ? elapsed : chosen, retail) };
            LastFrame = now;
            LastSample.store(sample, std::memory_order_release);
        }
        return sample.Seconds;
    }

    void FrameClock::SetStep(std::optional<float> seconds)
    {
        ChosenStep.store(seconds ? std::max(*seconds, 0.f) : -1.f, std::memory_order_relaxed);
    }

    float FrameClock::GetShare()
    {
        const float reference = GetRetailSeconds();
        return reference > 0.f ? GetSeconds() / reference : 1.f;
    }

    float FrameClock::WholeFrames(float wait, float rest)
    {
        const black::World* world = black::World::Get();
        if (!world)
        {
            return wait;
        }
        const float step = GetRetailSeconds() / std::max(world->Timer.Divisor, 1u);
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
