#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Path.hpp>

#include <memory>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    /// Draws a figure with smooth edges in its node, sharp at any resolution and UI SCALE.
    struct FOUNDRY_API Shape
    {
        /// The figure in node units, its origin the slot's. Many nodes can share one.
        std::shared_ptr<const Path> Figure = {};
        /// RGBA before inherited colour and opacity.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        /// Size the figure is drawn for. Where positive on an axis the figure is stretched from it to the slot.
        Point Natural = {};

        /// Reports the figure's intrinsic dimensions.
        ///
        /// @param tree Tree containing the component.
        /// @return Natural, or the far corner of the figure's bounds on an axis without one.
        Point ContentSize(const NodeTree& tree) const;

        /// Fills the figure.
        ///
        /// @param painter Recorder in the node's local coordinates.
        /// @param size Width and height of the arranged slot.
        void Draw(Painter& painter, Point size) const;
    };
}
