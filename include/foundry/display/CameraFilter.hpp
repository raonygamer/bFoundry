#pragma once

#include <foundry/host/render/FrameSurface.hpp>

namespace foundry::display
{
    /// Radial camera blur with a reusable half-resolution colour target.
    class FOUNDRY_API CameraFilter
    {
    public:
        /// @param renderer Recorder shared with the destination surface.
        explicit CameraFilter(host::render::Renderer& renderer) noexcept;
        /// Retire the target and programs after the last recorded use.
        ~CameraFilter();
        CameraFilter(const CameraFilter&) = delete;
        CameraFilter& operator=(const CameraFilter&) = delete;

        /// Transfer ownership of the static modules before recording.
        /// @param vertex Full-screen projection and tap generation.
        /// @param reduce Four-sample reduction.
        /// @param composite Three-sample composition.
        void SetShaders(host::render::ShaderHandle vertex, host::render::ShaderHandle reduce, host::render::ShaderHandle composite) noexcept;

        /// Minimum visible weight in the title at USA 0x173C4E.
        static constexpr float Threshold = 1.f / 128.f;

        /// Blend the filtered image over the scene, preserving alpha and depth.
        /// @param surface Current picture under the recording lock.
        /// @param projection Normalized centre followed by the two positive scale factors.
        /// @param intensity Blend weight.
        /// @param bounds Normalized top and bottom of the source region.
        /// @return Whether both passes were recorded.
        bool Record(host::render::FrameSurface& surface, const std::array<float, 4>& projection, float intensity, std::array<float, 2> bounds = { 0, 1 });

    private:
        host::render::Renderer& recorder;                                 ///< Owner of the device handles.
        host::render::ShaderHandle coordinates;                           ///< Projection shader.
        host::render::ShaderHandle reduction;                             ///< Half-resolution program.
        host::render::ShaderHandle composition;                           ///< Return to the scene.
        host::render::TargetHandle reduced;                               ///< Colour reused between passes.
        host::render::Format colorFormat = host::render::Format::Unknown; ///< Storage shared with the scene.
        host::render::Extent size;                                        ///< Allocated half-resolution dimensions.
    };
}
