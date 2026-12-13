#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    /// Fits a region of a game texture or a prompt image into the node, using Natural for measurement.
    struct FOUNDRY_API Image
    {
        /// Interpretation of the image handle.
        enum class Source : std::uint8_t
        {
            /// Interpret ID as the guest address of a Direct3D texture header and UV as the selected region.
            Texture,
            /// ID is the prompts' artwork's image, 1 plus its index (PromptAtlas), its ink centred in the box it
            /// is drawn in.
            Prompt
        };

        /// How to fit the source aspect ratio to the slot.
        enum class Scaling : std::uint8_t
        {
            /// Over the whole slot, its shape the slot's.
            Stretch,
            /// As large as fits in the slot, its shape its Natural size's, placed by Align.
            Contain,
            /// Crop around Align to fill the slot at the original aspect ratio. Prompt images use Contain
            /// instead.
            Cover
        };

        Source Kind = Source::Texture; ///< Selects a title texture or prompt artwork.
        std::uint32_t ID = 0;          ///< Borrowed texture address or one-based prompt image, zero to skip drawing.
        /// Normalized texture region, ignored for prompts.
        Rect UV = { 0.f, 0.f, 1.f, 1.f };
        /// Its size, in its node's units, and its shape where it is not stretched.
        Point Natural = {};
        Scaling Fit = Scaling::Stretch; ///< Sizing policy when natural dimensions are positive.
        /// Placement or crop anchor, zero at the top left and one at the bottom right.
        Point Align = { 0.5f, 0.5f };
        /// RGBA modulation of the source.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };

        /// Reports the image's intrinsic dimensions.
        ///
        /// @param tree Tree containing the component.
        /// @return Natural size in node units.
        Point ContentSize(const NodeTree& tree) const;
        /// Fits the source to the slot, skipping an empty box or missing image.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
