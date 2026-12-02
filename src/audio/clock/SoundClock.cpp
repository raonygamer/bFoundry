#include "SoundClock.hpp"
#include <atomic>
#include <blackout/Context.hpp>
#include <blackout/GPointer.hpp>

namespace audio
{
    namespace
    {
        // Retail audio advances its millisecond clock from this counter sample.
        // The timer setup also calls the same reader and must see the original result.
        struct RetailClock
        {
            static constexpr unsigned ReadCounter = 0x841a0, AdvanceReturn = 0x82217;
            static constexpr blackout::GPointer<std::uint32_t> LastCounter{ 0x2c02a4 };
        };

        const blackout::PlaybackState* s_Playback{};
        std::atomic<std::uint64_t> s_Observed{};
    }

    blackout::GuestFunction SoundClock::s_Sample{};

    bool SoundClock::start(const blackout::ModAPI& api, const blackout::PlaybackState& playback)
    {
        s_Playback = &playback;
        s_Observed.store(playback.revision());
        return api.registerHook(RetailClock::ReadCounter, sample, &s_Sample);
    }

    void SoundClock::sample(X86Context* cpu, std::uint8_t* base)
    {
        const auto caller = *blackout::GPointer<const unsigned>(cpu->esp);
        s_Sample(cpu, base);
        if (caller != RetailClock::AdvanceReturn)
            return;
        const auto revision = s_Playback->revision();
        if ((revision & 1) || revision != s_Observed.load(std::memory_order_relaxed))
        {
            *RetailClock::LastCounter = cpu->eax;
            s_Observed.store(revision, std::memory_order_relaxed);
        }
    }
}
