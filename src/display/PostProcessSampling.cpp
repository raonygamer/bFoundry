#include <blackout/display/PostProcessSampling.hpp>

#include <brunner/Presentation.hpp>

namespace blackout::display
{
    PostProcessSampling::PostProcessSampling(brunner::Presentation& presentation) noexcept :
        m_Presentation(presentation)
    {
        m_Presentation.setTargetResampling(&select);
    }

    PostProcessSampling::~PostProcessSampling()
    {
        m_Presentation.setTargetResampling(nullptr);
    }

    bool PostProcessSampling::select(const brunner::nv2a::TargetRead& read, brunner::nv2a::ResampleKernel& kernel) noexcept
    {
        // Rounding alone can put a target at the console's resolution slightly above one
        // rendered pixel per console pixel.
        constexpr float Upscaled = 1.01f;
        // A 3 texel box per tap keeps the glow chain. Blur taps are 7/6 texel apart, so each
        // covers that much.
        constexpr brunner::nv2a::ResampleKernel Glow{ 3.0f, 0.5f };
        constexpr brunner::nv2a::ResampleKernel Blur{ 7.0f / 6, 1.0f };
        // A blur between targets smaller than the scene reads texel for texel, whatever
        // their sizes.
        const bool blurring = read.SourceWidth < read.SceneWidth && read.DestinationWidth < read.SceneWidth;
        // Otherwise only a shrinking pass averages: upscaled taps would skip texels and ghost.
        const bool shrinking = read.SourceWidth > read.DestinationWidth || read.SourceHeight > read.DestinationHeight;
        if (!(read.Scale > Upscaled) || (!blurring && !shrinking))
        {
            return false;
        }
        kernel = blurring ? Blur : Glow;
        return true;
    }
}
