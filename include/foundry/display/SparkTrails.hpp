#pragma once

#include <foundry/black/Sparks.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/graphics/Scene.hpp>

namespace foundry::display
{
    /// Camera history and instanced ribbons for the scene's spark systems.
    class FOUNDRY_API SparkTrails
    {
    public:
        /// @param renderer Owner of the shared ribbon index buffer.
        explicit SparkTrails(host::render::Renderer& renderer) noexcept;
        /// Retire the indices in submission order.
        ~SparkTrails();
        SparkTrails(const SparkTrails&) = delete;
        SparkTrails& operator=(const SparkTrails&) = delete;

        /// Sample simulation time even when no picture is submitted.
        /// @param eye Current world-to-eye transform.
        /// @param time Simulation timestamp in seconds.
        /// @param delta Current simulation step in seconds.
        /// @param frozen Keep the last set of camera samples.
        /// @param reset Reproject the entire history in this camera.
        void Sample(const graphics::Projection& eye, float time, float delta, bool frozen, bool reset) noexcept;

        /// Record one instance per visible trajectory with only its live segments indexed.
        /// @param images Scene texture residency.
        /// @param view Main camera and viewport.
        /// @param projection Eye-to-clip transform before viewport inversion.
        /// @param emitters Simulation records borrowed during submission.
        /// @param draw Pipeline for the spark programs.
        /// @return Number of submitted trajectories.
        std::size_t Record(MaterialImages& images, const graphics::View& view, const graphics::Projection& projection, std::span<const black::SparkEmitter> emitters, const host::render::DrawCall& draw);

    private:
        /// One view in the shader's time series.
        struct Camera
        {
            graphics::Projection Eye;           ///< World to eye.
            float Time;                         ///< Simulation time.
            std::array<float, 3> Reserved = {}; ///< Complete the std140 slot.
        };

        /// Per-instance shader data.
        struct Trail
        {
            black::SparkMotion Motion;       ///< Two initial vectors.
            std::array<float, 4> TintBirth;  ///< Modulation and birth timestamp.
            std::array<float, 4> UV;         ///< Texture rectangle.
            std::array<float, 4> Parameters; ///< Half acceleration, half width and reciprocal duration.
        };

        /// One bounded vertex uniform page. Only populated entries are uploaded.
        struct Page
        {
            graphics::Projection Clip;        ///< Projection of the eye-space endpoints.
            std::array<Camera, 32> History;   ///< Most recent sample first.
            std::array<Trail, 160> Particles; ///< Visible trajectories in draw order.
        };

        static_assert(offsetof(Page, Particles) == 2624 && sizeof(Trail) == 80 && sizeof(Page) <= 16384);

        host::render::Renderer& recorder;   ///< Owner of resident geometry.
        host::render::BufferHandle indices; ///< Independent quads for the 31 intervals.
        Page page;                          ///< Scratch space retained across submissions.
        float minimumAge = 0;               ///< Skip the first two simulation steps.
        bool sampled = false;               ///< Whether the history has been initialized.
    };
}
