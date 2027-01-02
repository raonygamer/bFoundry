#pragma once

#include <foundry/black/Camera.hpp>
#include <foundry/black/Particles.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/graphics/Scene.hpp>

namespace foundry::display
{
    /// Draw the live particle lists as instanced quads.
    class FOUNDRY_API ParticleBatch
    {
    public:
        /// @param renderer Owner of the quad indices.
        explicit ParticleBatch(host::render::Renderer& renderer) noexcept;
        /// Retire the shared indices after their last draw.
        ~ParticleBatch();
        ParticleBatch(const ParticleBatch&) = delete;
        ParticleBatch& operator=(const ParticleBatch&) = delete;

        /// Copy live seeds in submission order. The vertex shader evaluates motion, orientation and lighting.
        /// @param images Resident scene textures.
        /// @param queues Simulation lists borrowed during recording.
        /// @param secondary Select the secondary camera list.
        /// @param now Simulation time in seconds.
        /// @param camera Particle lens and clip limits.
        /// @param eye World-to-view transform for directional light.
        /// @param view Current projection and viewport.
        /// @param draw Particle shader pair.
        /// @return Number of live instances submitted before frustum rejection.
        std::size_t Record(MaterialImages& images, const black::ParticleQueues& queues, bool secondary, float now, const black::ParticleView& camera, const graphics::Projection& eye, const graphics::View& view, const host::render::DrawCall& draw);

        /// Draw one ordered material list into its selected attachment.
        /// @param images Resident scene textures.
        /// @param queues Simulation lists borrowed during recording.
        /// @param index Zero for scene colour, one for glow, two for halo or three for the secondary camera.
        /// @param now Simulation time in seconds.
        /// @param camera Particle lens and clip limits.
        /// @param eye World-to-view transform for directional light.
        /// @param view Current projection and viewport.
        /// @param draw Particle shader pair.
        /// @return Number of live instances submitted before frustum rejection.
        std::size_t RecordList(MaterialImages& images, const black::ParticleQueues& queues, std::size_t index, float now, const black::ParticleView& camera, const graphics::Projection& eye, const graphics::View& view, const host::render::DrawCall& draw);

        /// Finish submission even when the frame was skipped.
        /// @param queues Lists to return to the simulation.
        /// @param secondary Select only the secondary list.
        static void Consume(black::ParticleQueues& queues, bool secondary) noexcept;

    private:
        using Vector = std::array<float, 4>; ///< One std140 slot.

        /// Vertex uniforms shared by consecutive blocks of one effect.
        struct Page
        {
            graphics::Projection Clip;                  ///< World to clip.
            std::array<Vector, 3> Colors;               ///< Colour over life.
            std::array<Vector, 2> Light;                ///< Lighting endpoints.
            Vector LightTime;                           ///< Unit light direction in eye space and simulation time.
            Vector Motion;                              ///< Vertical acceleration coefficient, initial and final speeds and change time.
            Vector Curve;                               ///< Acceleration coefficient, displacement offset, inverse lifetime and colour transition.
            Vector Spin;                                ///< Angular motion.
            Vector Size;                                ///< Diameters and phase.
            Vector Slope;                               ///< Normal coefficients, alpha cutoff and mode.
            Vector Depth;                               ///< Clip range and reciprocal fade widths.
            Vector Scale;                               ///< Half-size factors and lens window.
            Vector Bounds;                              ///< Minimum width, maximum extents and flat shading.
            std::array<black::ParticleSeed, 320> Seeds; ///< Active slots only.
        };

        static_assert(offsetof(Page, Seeds) == 288 && sizeof(Page) <= 16384);

        /// @param style Common appearance and motion.
        /// @param camera Lens used to scale the depth fades.
        /// @param eye World to eye transform.
        /// @param distanceScale Zoom correction shared by the entire list.
        void Prepare(const black::ParticleStyle& style, const black::ParticleView& camera, const graphics::Projection& eye, float distanceScale) noexcept;

        host::render::Renderer& recorder;   ///< Renderer shared with other scene passes.
        host::render::BufferHandle indices; ///< One reusable quad.
        Page page;                          ///< Reused across lists and frames.
    };
}
