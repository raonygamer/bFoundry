#include "SoundCountdown.hpp"
#include "FrameCounter.hpp"

namespace simulation
{
    namespace
    {
        // US retail mixer update calls its per-frame countdown after servicing audio.
        struct MixerCountdown
        {
            static constexpr unsigned Decrement = 0x14B4F5, Finish = 0x14B559;
        };

        FrameCounter s_Counter;
        blackout::GuestFunction s_Decrement{}, s_Finish{};

        void advance(X86Context* cpu, std::uint8_t* base)
        {
            (s_Counter.advance() ? s_Decrement : s_Finish)(cpu, base);
        }
    }

    bool SoundCountdown::start(const blackout::ModAPI& api)
    {
        s_Counter = {};
        s_Finish = api.resolveFunction(MixerCountdown::Finish);
        return s_Finish && api.registerHook(MixerCountdown::Decrement, advance, &s_Decrement);
    }
}
