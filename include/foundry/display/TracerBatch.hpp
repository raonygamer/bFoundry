#pragma once

#include <foundry/black/SceneEffects.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/graphics/Scene.hpp>

namespace foundry::display
{
    /// Endpoints for the active projectile and laser slots. One indexed mesh supplies both planes.
    class FOUNDRY_API TracerBatch
    {
    public:
        /// @param renderer Owner of the immutable crossed quad indices.
        explicit TracerBatch(host::render::Renderer& renderer) noexcept;
        /// Retire the mesh in recording order.
        ~TracerBatch();
        TracerBatch(const TracerBatch&) = delete;
        TracerBatch& operator=(const TracerBatch&) = delete;

        /// @param list Freshly initialized scene list.
        void Reset(black::Tracers& list) noexcept;
        /// @param slot Segment selected by the title.
        /// @param start Shot origin.
        /// @param end Shot endpoint.
        /// @param kind Projectile sprite or laser.
        /// @param crossed Whether both planes should be drawn.
        void Set(std::size_t slot, const black::Vector4& start, const black::Vector4& end, std::uint32_t kind, bool crossed) noexcept;
        /// @param list Active projectile timers for one simulation step.
        static void Advance(black::Tracers& list) noexcept;
        /// @param list Clear single-frame requests even when a picture was skipped.
        static void Consume(black::Tracers& list) noexcept;
        /// @param images Shared sprite residency.
        /// @param list Live projectile timers and sprite references.
        /// @param view Current scene projection.
        /// @param draw Packaged shader pair.
        /// @return Submitted beam count across the three sprites.
        std::size_t Record(MaterialImages& images, const black::Tracers& list, const graphics::View& view, const host::render::DrawCall& draw);

    private:
        /// Fourth lanes encode sprite kind and remaining ticks.
        struct Beam
        {
            black::Vector4 Start; ///< Origin and kind.
            black::Vector4 End;   ///< Endpoint and timer.
        };

        /// Active segments for one sprite. At most two sight segments plus sixteen extra beams.
        struct Parameters
        {
            graphics::Projection Clip;                     ///< Scene projection.
            std::array<Beam, black::Tracers::Count> Beams; ///< Contiguous active prefix.
        };

        host::render::Renderer& recorder;                             ///< Owner of the recording stream.
        host::render::BufferHandle indices;                           ///< Two quads, also usable as a single plane.
        std::array<Beam, black::Tracers::SegmentCount> segments = {}; ///< Source endpoints by title slot.
        std::array<bool, black::Tracers::SegmentCount> active = {};   ///< Endpoints written for this scene.
    };
}
