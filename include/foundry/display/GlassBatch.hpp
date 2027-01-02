#pragma once

#include <foundry/black/Glass.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/graphics/Scene.hpp>

#include <unordered_map>

namespace foundry::display
{
    /// Resident world panes and moving fragments grouped by glass surface.
    class FOUNDRY_API GlassBatch
    {
    public:
        /// @param renderer Owner of the pane and shard buffers.
        /// @param tracker Shared physical memory observations for streamed geometry.
        GlassBatch(host::render::Renderer& renderer, host::support::MemoryWatch& tracker) noexcept;
        /// Retire storage after previously recorded frames.
        ~GlassBatch();
        GlassBatch(const GlassBatch&) = delete;
        GlassBatch& operator=(const GlassBatch&) = delete;

        /// @param images Shared surface textures.
        /// @param list Current unit and simulation lists.
        /// @param eye Camera position.
        /// @param right World X and Z of the lateral camera axis.
        /// @param view Scene projection, extent and atmosphere.
        /// @param draw Packaged glass shaders.
        /// @return Number of intact panes and moving fragments submitted.
        std::size_t Record(MaterialImages& images, const black::Glass& list, const std::array<float, 3>& eye, const std::array<float, 2>& right, const graphics::View& view, const host::render::DrawCall& draw);

    private:
        /// Stable until the streamed allocation changes or leaves the scene.
        struct Unit
        {
            host::support::MemoryWatch::RangeState Range; ///< Geometry only, excluding visibility.
            host::render::BufferHandle Buffer;            ///< Seven vectors per pane.
            std::uint64_t Hash = 0;                       ///< Content fingerprint when tracking is unavailable.
            std::uint64_t Frame = 0;                      ///< Last submitted frame.
            std::size_t Size = 0;                         ///< Allocated bytes.
        };

        /// Packed prefix of a moving shard, omitting its simulation state.
        struct Fragment
        {
            black::GlassPane Shape;          ///< Four local corners, normal and UVs.
            std::array<float, 16> Transform; ///< Current pose.
        };

        /// @param group Streamed world geometry.
        /// @return Resident vertex storage, updated on content changes.
        host::render::BufferHandle Bind(const black::GlassUnit& group);

        host::render::Renderer& recorder;                     ///< Recording owner.
        host::support::MemoryWatch& watch;                    ///< Session write tracking.
        host::render::BufferHandle indices;                   ///< World and shard winding orders.
        host::render::BufferHandle moving;                    ///< Shared buffer for the eight simulation pages.
        std::unordered_map<bjit::guest::Address, Unit> units; ///< Streamed geometry by address.
        std::array<Fragment, 8 * 32> fragments;               ///< Bounded staging for all active materials.
    };
}
