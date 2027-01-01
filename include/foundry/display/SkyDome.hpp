#pragma once

#include <foundry/graphics/Scene.hpp>
#include <foundry/host/render/Renderer.hpp>

namespace foundry::display
{
    /// Procedural sky using a shared sector index buffer and the scene's material textures.
    class FOUNDRY_API SkyDome
    {
    public:
        /// @param renderer Recorder owning the sky indices.
        explicit SkyDome(host::render::Renderer& renderer) noexcept;
        /// Retire the sector indices after the last use.
        ~SkyDome();
        SkyDome(const SkyDome&) = delete;
        SkyDome& operator=(const SkyDome&) = delete;

        /// Prepare the colour columns before the cloud layer is selected.
        /// @param tint Gradient modulation supplied by this camera.
        void Prepare(const std::array<float, 3>& tint) noexcept;

        /// Select the cloud coordinates and modulation for this view.
        /// @param tint Sky modulation.
        /// @param planar Use a projection on the horizontal plane.
        void Select(const std::array<float, 3>& tint, bool planar) noexcept;

        /// Draw all meridians in one instanced submission.
        /// @param view Camera and viewport.
        /// @param draw Sky programs and bound material images.
        /// @return Whether the sky was recorded.
        bool Record(const graphics::View& view, const host::render::DrawCall& draw);

    private:
        /// Fragment block shared by both sky projections.
        struct Parameters
        {
            std::array<float, 3> GradientTint = { 1.f, 1.f, 1.f }; ///< Colour of the authored gradient.
            std::uint32_t Planar = 0;                              ///< Projection selector.
            std::array<float, 3> Tint = { 1.f, 1.f, 1.f };         ///< Final tint.
            std::uint32_t HasGradient = 0;                         ///< Presence of the gradient image.
        };

        static_assert(sizeof(Parameters) == 32 && offsetof(Parameters, Tint) == 16);

        host::render::Renderer& recorder;   ///< Device command stream.
        host::render::BufferHandle indices; ///< One sector with eight rows.
        Parameters parameters;              ///< Current camera settings.
    };
}
