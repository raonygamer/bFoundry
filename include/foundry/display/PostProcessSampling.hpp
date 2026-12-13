#pragma once

#include <foundry/Export.hpp>

#include <runner/nv2a/TargetResampling.hpp>

namespace runner
{
    class Presentation;
}

namespace foundry::display
{
    // Keeps the width and brightness of the game's glow and blur chain above console
    // resolution: has bRunner average a box of taps where a pass shrinks an upscaled target,
    // or blurs between targets smaller than the scene, for as long as it lives.
    class FOUNDRY_API PostProcessSampling
    {
    public:
        // presenter outlives it.
        explicit PostProcessSampling(runner::Presentation& presenter) noexcept;
        ~PostProcessSampling();
        PostProcessSampling(const PostProcessSampling&) = delete;
        PostProcessSampling& operator=(const PostProcessSampling&) = delete;

        static bool Select(const runner::nv2a::TargetRead& read, runner::nv2a::ResampleKernel& kernel) noexcept;

    private:
        runner::Presentation& presentation;
    };
}
