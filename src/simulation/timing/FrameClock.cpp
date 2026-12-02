#include "FrameClock.hpp"
#include <algorithm>
#include <atomic>
#include <blackout/Context.hpp>
#include <chrono>
#include <mutex>

namespace simulation
{
    namespace
    {
        struct RetailClock
        {
            static constexpr blackout::GPointer<const std::uint32_t> Frame{ 0x2F4368 };
            static constexpr blackout::GPointer<const float> Delta{ 0x2F3A38 };
            static constexpr std::uint32_t UpdateTimer = 0xBE3F0, WaitForLoader = 0x1F9130;
        };

        struct Sample
        {
            std::uint32_t Frame;
            float Seconds;
        };

        std::atomic<Sample> s_Sample{};
        std::mutex s_Mutex;
        std::chrono::steady_clock::time_point s_Last;
        blackout::GuestFunction s_Update, s_Wait;

        struct LoaderWait
        {
            std::uint32_t ReturnAddress, Argument;
        };

        void update(X86Context* cpu, std::uint8_t* base)
        {
            const blackout::GPointer<GameTimer> timer(cpu->ecx);
            const auto steps = timer->steps();
            const auto time = timer->Time;
            s_Update(cpu, base);
            const auto delta = FrameClock::seconds();
            timer->Delta = delta / std::max(timer->Divisor, 1u);
            timer->Time = time + static_cast<float>((timer->steps() - steps) * delta);
        }
    }

    double GameTimer::steps() const
    {
        return WholeSteps + static_cast<double>(PartialSteps) / std::max(Divisor, 1u);
    }

    bool FrameClock::start(const blackout::ModAPI& api)
    {
        s_Last = {};
        s_Sample.store({});
        return api.registerHook(RetailClock::UpdateTimer, update, &s_Update) &&
               api.registerHook(RetailClock::WaitForLoader, [](X86Context* cpu, std::uint8_t*)
        {
            cpu->esp += sizeof(LoaderWait);
        }, &s_Wait);
    }

    float FrameClock::retailSeconds()
    {
        return *RetailClock::Delta;
    }

    float FrameClock::seconds()
    {
        const auto frame = *RetailClock::Frame;
        auto sample = s_Sample.load(std::memory_order_acquire);
        if (sample.Frame == frame && sample.Seconds > 0.f)
            return sample.Seconds;
        std::lock_guard lock(s_Mutex);
        sample = s_Sample.load(std::memory_order_relaxed);
        if (sample.Frame != frame || sample.Seconds <= 0.f)
        {
            const auto now = std::chrono::steady_clock::now();
            const auto limit = retailSeconds();
            const auto elapsed = s_Last == decltype(s_Last){} ? limit : std::chrono::duration<float>(now - s_Last).count();
            sample = { frame, std::min(elapsed, limit) };
            s_Last = now;
            s_Sample.store(sample, std::memory_order_release);
        }
        return sample.Seconds;
    }

    float FrameClock::share()
    {
        const auto reference = retailSeconds();
        return reference > 0 ? seconds() / reference : 1.f;
    }

    float FrameClock::wholeFrames(float wait, float rest)
    {
        const auto world = *GameTimer::World;
        const float step = retailSeconds() / std::max(world->Divisor, 1u);
        if (!(world->Delta < step) || step <= 0)
            return wait;
        int frames = 0;
        for (float left = wait; left > 0 && frames < 4096; left -= step)
            ++frames;
        return std::max(frames, 1) * step + rest;
    }
}
