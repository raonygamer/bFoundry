#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    class NodeTree;

    /// Arranges children along one axis and aligns each independently across it.
    ///
    /// Fixed, fitted and fractional lengths reserve space first. Fill children divide the remainder by weight,
    /// using one for a nonpositive Value. Justify positions the group in any unused space. Absolute children are
    /// overlaid separately and contribute nothing to measurement.
    struct FOUNDRY_API Stack
    {
        /// Direction in which siblings consume space.
        enum class Axis : std::uint8_t
        {
            /// Place children from top to bottom.
            Vertical,
            Horizontal ///< Place children from left to right.
        };

        Axis Direction = Axis::Vertical; ///< Primary axis used for sizing and placement.
        float Spacing = 0.f;             ///< Distance between consecutive children in addition to their margins.
        float Justify = 0.f;             ///< Fraction of unused space placed before the group, zero to one.

        /// Combines non-absolute children with spacing and margins.
        ///
        /// @param tree Tree containing the component.
        /// @param node Node owning the stack.
        /// @return Total requested length along the stack and largest request across it, in node coordinates.
        Point Measure(const NodeTree& tree, NodeID node) const;
        /// Divides remaining space among weighted fills, aligns each child across the stack and overlays absolute
        /// children separately.
        ///
        /// @param tree Tree containing the component.
        /// @param node Node owning the stack.
        /// @param content Interior rectangle after padding.
        void Arrange(NodeTree& tree, NodeID node, Rect content) const;
    };
}
