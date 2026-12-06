#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

namespace foundry::ui::scene
{
    class NodeTree;

    // A kind of node, built whole each time it is constructed: the node and the children and
    // components under it, of which other blueprints may build parts. Subclassed by the
    // runtime and by mods, which restyle a part by constructing their own in its place.
    class FOUNDRY_API NodeBlueprint
    {
    public:
        virtual ~NodeBlueprint() = default;

        // Builds it as parent's last child, and gives its node.
        virtual NodeID construct(NodeTree& tree, NodeID parent) const = 0;

    protected:
        NodeBlueprint() = default;
        NodeBlueprint(const NodeBlueprint&) = default;
        NodeBlueprint& operator=(const NodeBlueprint&) = default;
    };
}
