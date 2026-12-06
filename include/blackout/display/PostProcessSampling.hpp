#pragma once

#include <blackout/Export.hpp>

#include <brunner/nv2a/TargetResampling.hpp>

namespace brunner
{
    class Presentation;
}

namespace blackout::display
{
    // Keeps the width and brightness of the game's glow and blur chain above console
    // resolution: has bRunner average a box of taps where a pass shrinks an upscaled target,
    // or blurs between targets smaller than the scene, for as long as it lives.
    class BLACKOUT_API PostProcessSampling
    {
    public:
        // presentation outlives it.
        explicit PostProcessSampling(brunner::Presentation& presentation) noexcept;
        ~PostProcessSampling();
        PostProcessSampling(const PostProcessSampling&) = delete;
        PostProcessSampling& operator=(const PostProcessSampling&) = delete;

        static bool select(const brunner::nv2a::TargetRead& read, brunner::nv2a::ResampleKernel& kernel) noexcept;

    private:
        brunner::Presentation& m_Presentation;
    };
}
