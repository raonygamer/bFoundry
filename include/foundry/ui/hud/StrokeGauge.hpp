#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Path.hpp>

#include <memory>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;
}

namespace foundry::ui::hud
{
    /// A row of equal figures, lit from the left, that shows a share by how many are lit.
    struct FOUNDRY_API StrokeGauge
    {
        std::shared_ptr<const scene::Path> Figure = {}; ///< One stroke, from its cell's top left corner.
        scene::Point Cell = {};                         ///< Extent of a stroke.
        float Pitch = 0.f;                              ///< Distance between the starts of two strokes, less than a cell where they overlap.
        unsigned Count = 0;                             ///< Strokes in the row.
        unsigned Lit = 0;                               ///< How many are lit, from the left.
        /// RGBA of the lit strokes.
        scene::Colour LitTint = { 1.f, 1.f, 1.f, 1.f };
        /// RGBA of the others.
        scene::Colour SpentTint = { 1.f, 1.f, 1.f, 0.2f };
        float LitScale = 1.f; ///< Size of the lit strokes about their middles.

        /// Measures the row.
        ///
        /// @param tree Tree containing the component.
        /// @return Extent from the first stroke's cell to the last's.
        scene::Point ContentSize(const scene::NodeTree& tree) const;
        /// Draws the spent strokes and the lit ones over them.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Extent of the arranged slot.
        void Draw(scene::Painter& painter, scene::Point size) const;
    };
}
