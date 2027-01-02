#pragma once

#include <foundry/graphics/FilterGraph.hpp>

#include <cstdint>

namespace foundry::display
{
    /// Raster and sampling policy for light volumes and glowing particles.
    enum class GlowStyle : std::uint8_t
    {
        Original, ///< Preserve the apparent width of the title's glow when upscaling.
        Sharp     ///< Rasterise and filter main emission at scene resolution.
    };

    /// Two depth-tested emission layers, separable blur and temporal accumulation.
    class FOUNDRY_API SceneGlow
    {
    public:
        /// @param renderer Recorder owning all targets.
        explicit SceneGlow(host::render::Renderer& renderer) noexcept;
        /// Retire attachments and owned programs in command order.
        ~SceneGlow();
        SceneGlow(const SceneGlow&) = delete;
        SceneGlow& operator=(const SceneGlow&) = delete;

        /// Retire scene targets and temporal history together, preserving installed shaders.
        void Reset();

        /// Change the emission filter between pictures on the recording thread.
        /// @param requested New style. A change discards the previous style's history.
        void SetStyle(GlowStyle requested) noexcept;

        /// Install the offline fragment programs before the first picture. Transfers ownership.
        /// @param blur Separable blur and accumulation.
        /// @param scale Full-screen texture sampling.
        void SetShaders(host::render::ShaderHandle blur, host::render::ShaderHandle scale);

        /// Install the optional full-resolution path alongside the standard programs.
        /// @param blur Separable blur and accumulation.
        /// @param scale Full-screen texture sampling.
        /// @param sharp Full-resolution reconstruction. Without it, Sharp falls back to Original.
        void SetShaders(host::render::ShaderHandle blur, host::render::ShaderHandle scale, host::render::ShaderHandle sharp);

        /// Begin emission against scene depth. Leave depth writes disabled.
        /// @param surface Admitted native picture.
        /// @return Emission extent, empty if the effect is unavailable.
        host::render::Extent Begin(host::render::FrameSurface& surface);
        /// Borrow the quarter-resolution attachments before main glow, with independent cleared depth.
        /// @param surface Active main picture.
        /// @return Raster extent for the secondary camera, empty on failure.
        host::render::Extent BeginReflection(host::render::FrameSurface& surface);
        /// Blur the reflected picture without sampling or changing temporal glow history.
        /// @param surface Main picture to resume.
        /// @return Sampled image valid until the next use of the reduced attachments.
        host::render::TargetHandle ResolveReflection(host::render::FrameSurface& surface);

        /// Begin the optional eighth-resolution layer in the same picture.
        /// @return Halo extent, empty if allocation failed.
        host::render::Extent BeginHalo();
        /// Finish both emission passes and return to the scene for full-resolution particles.
        /// @param surface Picture passed to Begin.
        /// @param cut Discard history on a camera discontinuity.
        /// @return Full scene dimensions.
        host::render::Extent Resolve(host::render::FrameSurface& surface, bool cut);
        /// Add resolved glow after the scene particles, then optionally blur the combined picture.
        /// @param surface Picture passed to Begin.
        /// @param blurAmount Weight of the optional full-scene blur after the glow.
        void Composite(host::render::FrameSurface& surface, float blurAmount);

    private:
        /// Persistent resources at one scale.
        struct Layer
        {
            host::render::TargetHandle Color; ///< Emission and vertical blur destination.
            host::render::TargetHandle Depth; ///< Downsampled scene depth.
        };

        /// @param surface Picture supplying size and colour precision.
        /// @param shareDepth Whether to test against main depth.
        /// @return Dimensions of the first layer.
        host::render::Extent Start(host::render::FrameSurface& surface, bool shareDepth);

        /// @param layer Target set to release.
        void Release(Layer& layer);
        /// @param layer Target set to prepare for emission.
        /// @param extent Reduced raster size.
        /// @return Actual raster dimensions or zero.
        host::render::Extent Open(Layer& layer, host::render::Extent extent);
        /// @param surface Admitted frame.
        /// @param output Compiled blur result.
        /// @param destination Quarter-resolution colour, temporal history or empty for the scene.
        /// @param blend Final colour blending.
        /// @param opacity Weight for the final upsample.
        /// @return Whether all required passes were submitted.
        bool Filter(host::render::FrameSurface& surface, Identifier output, host::render::TargetHandle destination, host::render::BlendState blend = {}, float opacity = 1.f);
        host::render::Renderer& recorder;                                 ///< Shared recording device.
        graphics::FilterGraph graph;                                      ///< Compiled colour passes and their temporary storage.
        host::render::ShaderHandle vertex;                                ///< Borrowed full-screen triangle.
        host::render::ShaderHandle depthShader;                           ///< Borrowed depth resampling program.
        host::render::ShaderHandle blurShader;                            ///< Separable emission and scene filter.
        host::render::ShaderHandle scaleShader;                           ///< Composite and screen blur.
        host::render::Format colorFormat = host::render::Format::Unknown; ///< Storage shared with the scene.
        host::render::Extent size;                                        ///< Scene resolution for this allocation.
        host::render::Extent quarter;                                     ///< Reflection and original glow resolution.
        host::render::ShaderHandle sharpShader;                           ///< Full-resolution reconstruction.
        host::render::TargetHandle emission;                              ///< Full-resolution colour, allocated only for Sharp.
        host::render::TargetHandle sceneDepth;                            ///< Borrowed until composition.
        Layer glow;                                                       ///< Quarter-resolution light and particle target.
        Layer halo;                                                       ///< Optional eighth-resolution particle target.
        host::render::TargetHandle history;                               ///< Last accumulated picture.
        bool resolved = false;                                            ///< History contains the current picture.
        bool fresh = true;                                                ///< Overwrite history on the next resolve.
        GlowStyle style = GlowStyle::Original;                            ///< Retained across surface resets.
        bool wide = false;                                                ///< This picture includes the halo layer.
    };
}
