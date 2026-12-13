#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <string>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    /// Draws the active device's button or key through ButtonGlyphs and follows device changes automatically. The
    /// node fits the natural glyph box and centres it in its slot.
    struct FOUNDRY_API ButtonGlyph
    {
        /// Console index, including 0 for Confirm, 1 for Back, 8 for the combined up/down artwork and 12 for
        /// Start.
        std::int32_t Button = 0;
        /// As "K:ENTER".
        std::string Key;
        /// Requested glyph box in local units.
        Point Natural = { 20.f, 20.f };
        /// Colour applied to the white artwork.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };

        /// Reports the space reserved even when artwork is missing.
        ///
        /// @param tree Tree containing the component.
        /// @return Natural glyph dimensions.
        Point ContentSize(const NodeTree& tree) const;
        /// Centres the active device's glyph in the slot when available.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
