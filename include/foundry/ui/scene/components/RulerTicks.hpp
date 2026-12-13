#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;

    /// Draws alternating long and short ticks down a slot. Long ticks repeat at each spacing and short ticks sit
    /// halfway between.
    struct FOUNDRY_API RulerTicks
    {
        /// RGBA shared by all strokes.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        float Spacing = 20.f;  ///< Distance between consecutive long ticks, positive to draw.
        float Long = 9.7f;     ///< Length of each major tick.
        float Short = 4.f;     ///< Length of the intermediate ticks.
        float Thickness = 1.f; ///< Height of each horizontal stroke.
        bool Leftward = false; ///< Whether ticks extend left from the slot's right edge.
        float Offset = 0.f;    ///< Vertical scroll in node units, repeating every spacing.

        /// Records alternating long and short ticks whose centres fall inside the slot.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
