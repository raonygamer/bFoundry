#pragma once

#include <foundry/black/DecalList.hpp>
#include <foundry/graphics/Scene.hpp>
#include <foundry/host/render/Renderer.hpp>

namespace foundry::display
{
    /// Persistent impact rings. Only group poses and edited marks change between views.
    class FOUNDRY_API DecalBatch
    {
    public:
        /// @param renderer Device receiving the mark table and ordered draws.
        explicit DecalBatch(host::render::Renderer& renderer) noexcept;
        /// Retire device buffers after the last draw.
        ~DecalBatch();
        DecalBatch(const DecalBatch&) = delete;
        DecalBatch& operator=(const DecalBatch&) = delete;

        /// @param eye Camera position in world space.
        /// @param scale Camera distance multiplier at USA 0x15AD9D.
        void Begin(const std::array<float, 3>& eye, float scale) noexcept;
        /// @param list Active world rings at USA 0x16C510.
        void CollectWorld(const black::DecalList& list) noexcept;
        /// @param list Rigid attachments at USA 0x16C4C0.
        void CollectProps(const black::DecalList& list) noexcept;
        /// @param list Component attachments at USA 0x16C440.
        void CollectParts(const black::DecalList& list) noexcept;
        /// @param view Camera and raster extent.
        /// @param draw Packaged shader pair and atlas.
        /// @return Number of marks submitted for vertex-stage visibility testing.
        std::size_t Record(const graphics::View& view, const host::render::DrawCall& draw);

    private:
        /// Shared by all quads in a group. World rings share the identity in slot zero.
        struct Parameters
        {
            graphics::Projection Clip;                                                                         ///< World to clip transform.
            std::array<float, 4> Eye;                                                                          ///< XYZ and reciprocal squared range.
            std::array<graphics::Affine, 1 + black::DecalList::PropCount + black::DecalList::PartCount> Poses; ///< Current local transforms.
        };

        /// Modified interval pending a successful frame admission.
        struct Ring
        {
            std::uint16_t Count = 0; ///< Visible entries in this frame.
            std::uint16_t Known = 0; ///< Initialized prefix in the CPU mirror.
            std::uint16_t First = 0; ///< First changed record.
            std::uint16_t End = 0;   ///< One past the last changed record.
        };

        /// @param list Pool owning this ring.
        /// @param index Original ring index.
        /// @param pose Current attachment, or identity for the world.
        void Collect(const black::DecalList& list, std::size_t index, const graphics::Affine& pose) noexcept;

        host::render::Renderer& recorder;                           ///< Owner of the recording stream.
        host::render::BufferHandle indices;                         ///< One quad shared by every instance.
        host::render::BufferHandle storage;                         ///< Device-local mark table.
        Parameters parameters = {};                                 ///< Projection, distance and current group poses.
        std::array<Ring, black::DecalList::GroupCount> rings = {};  ///< Upload and visibility state.
        std::array<black::Decal, black::DecalList::Capacity> marks; ///< Initialized prefixes remain valid across frames.
    };
}
