#include "PostProcessSampling.hpp"

namespace display
{
    bool PostProcessSampling::select(const blackout::TargetRead& read, blackout::ResampleKernel& kernel)
    {
        // Rounding alone can put a native target slightly above one host texel per console texel.
        constexpr float upscaled = 1.01f;
        // A 3 texel box per tap keeps the glow chain. Blur taps are 7/6 texel apart, so each covers that much.
        constexpr blackout::ResampleKernel glow{ 3.0f, 0.5f }, blur{ 7.0f / 6, 1.0f };
        // A blur between targets smaller than the scene reads texel for texel, whatever their sizes.
        const bool blurring = read.SourceWidth < read.SceneWidth && read.DestinationWidth < read.SceneWidth;
        // Otherwise only a shrinking pass averages: upscaled taps would skip texels and ghost.
        const bool shrinking = read.SourceWidth > read.DestinationWidth || read.SourceHeight > read.DestinationHeight;
        if (!(read.Scale > upscaled) || (!blurring && !shrinking))
            return false;
        kernel = blurring ? blur : glow;
        return true;
    }

    bool PostProcessSampling::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::TargetResampling s_Policy{ select };
        return api.publishService(blackout::TargetResamplingService, &s_Policy);
    }
}
