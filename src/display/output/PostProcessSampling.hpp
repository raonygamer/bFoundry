#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/TargetResampling.hpp>

namespace display
{
    // Keeps the width and brightness of the game's glow and blur chain above console resolution.
    class PostProcessSampling
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static bool select(const blackout::TargetRead& read, blackout::ResampleKernel& kernel);
    };
}
