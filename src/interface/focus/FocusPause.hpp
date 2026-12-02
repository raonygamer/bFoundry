#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/PlaybackState.hpp>

namespace presentation
{
    class FocusPause
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();

        static const blackout::PlaybackState& state();

    private:
        static bool requested(void* window);
        static std::uint64_t sample();
        static void swap(X86Context* cpu, std::uint8_t* base);
        static blackout::GuestFunction s_Swap;
    };
}
