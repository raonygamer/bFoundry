#pragma once

#include <foundry/black/GrassField.hpp>
#include <foundry/graphics/Scene.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/support/MemoryWatch.hpp>

namespace foundry::display
{
    /// Resident ground-cover placements for a single strip in the unit geometry arena.
    class FOUNDRY_API GroundCover
    {
    public:
        /// @param renderer Recorder owning the placement buffer.
        explicit GroundCover(host::render::Renderer& renderer) noexcept;
        /// Retire placements after the last draw using them.
        ~GroundCover();
        GroundCover(const GroundCover&) = delete;
        GroundCover& operator=(const GroundCover&) = delete;

        /// @param pipeline Destination for the packed ground-cover vertex declaration.
        static void SetLayout(host::render::PipelineDescription& pipeline) noexcept;

        /// Submit the visible strip prefixes as one ordered indexed batch.
        /// @param watch Physical writes to the packed placements.
        /// @param view Current world projection and extent.
        /// @param field Culling output for this unit.
        /// @param light Ambient offset and scale for placement brightness.
        /// @param draw Shared pipeline, texture and resident vertex stream.
        /// @param indices Resident strip indices.
        /// @param length Total number of indices in the strip.
        /// @param offset Signed vertex offset for the resident vertex window.
        /// @return Number of visible patches submitted.
        std::size_t Record(host::support::MemoryWatch& watch, const graphics::View& view, const black::GrassField& field, const std::array<float, 2>& light, const host::render::DrawCall& draw, host::render::BufferHandle indices, std::uint32_t length, std::int32_t offset);

    private:
        /// Changes to a patch are tracked in culling order, independently of distance sorting.
        struct Slot
        {
            host::support::MemoryWatch::RangeState Range; ///< Last observed source.
            std::uint64_t Hash = 0;                       ///< Fingerprint when tracking is unavailable.
            std::size_t Bytes = 0;                        ///< Uploaded extent.
        };

        host::render::Renderer& recorder;      ///< Recording stream borrowed from the scene.
        host::render::BufferHandle placements; ///< One packed word per placement.
        std::array<Slot, 64> slots;            ///< Capacity of the title's visibility list.
    };
}
