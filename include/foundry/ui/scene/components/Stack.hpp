#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    class NodeTree;

    // Lays its node's children out one after another, down or across, Spacing apart. Along
    // its direction, each takes its Fixed length, what it measures where it fits, its
    // fraction of the stack's, or, where it fills, a share of what is left by its Value as a
    // weight (1 where 0); where nothing fills, Justify places them together, from the start
    // (0) to the end (1). Across, each takes its slot by its own layout, as in a node
    // without one. It measures its children's lengths and spacing along, and the widest
    // across, so that a stack can fit them. Its absolute children (Layout::Absolute) are
    // laid out apart, over its content.
    struct FOUNDRY_API Stack
    {
        enum class Axis : std::uint8_t
        {
            Vertical,
            Horizontal
        };

        Axis Direction = Axis::Vertical;
        float Spacing = 0.f;
        float Justify = 0.f;

        Point measure(const NodeTree& tree, NodeID node) const;
        void arrange(NodeTree& tree, NodeID node, Rect content) const;
    };
}
