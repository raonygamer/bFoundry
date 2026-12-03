#pragma once
#include <cstdint>

namespace blackout
{
    // A pass reading a colour render target that is drawn above its console resolution. Sizes are console texels.
    struct TargetRead
    {
        std::uint32_t SourceWidth, SourceHeight, DestinationWidth, DestinationHeight, SceneWidth, SceneHeight;
        float Scale;
    };

    // Each tap averages a box this many console texels across, sampled at this density per host texel.
    struct ResampleKernel
    {
        float Footprint{}, Density{};
    };

    // Optional policy. Without a provider, taps read the upscaled target directly.
    struct TargetResampling
    {
        bool (*Select)(const TargetRead&, ResampleKernel&);

        bool select(const TargetRead& read, ResampleKernel& kernel) const
        {
            return Select(read, kernel);
        }
    };

    inline constexpr char TargetResamplingService[] = "render.sampling.targets.1";
}
