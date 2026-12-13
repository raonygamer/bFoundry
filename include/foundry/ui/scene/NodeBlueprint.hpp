#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

namespace foundry::ui::scene
{
    class NodeTree;

    /// Builds a reusable node design with its children and components.
    ///
    /// Runtime and mod subclasses can compose other blueprints or supply their own parts to restyle a subtree.
    class FOUNDRY_API NodeBlueprint
    {
    public:
        /// Releases the blueprint without affecting nodes it has already built.
        virtual ~NodeBlueprint() = default;

        /// Adds a fresh subtree as the parent's last child.
        ///
        /// @param tree Tree that owns the result.
        /// @param parent Existing parent in that tree.
        /// @return Root of the new subtree.
        virtual NodeID Construct(NodeTree& tree, NodeID parent) const = 0;

    protected:
        /// Allows runtime and mod subclasses to define reusable subtrees.
        NodeBlueprint() = default;
        /// Allows copying a design independently of any nodes it created.
        NodeBlueprint(const NodeBlueprint&) = default;
        /// Assigns the base of a reusable design without changing existing nodes.
        ///
        /// @return The destination blueprint.
        NodeBlueprint& operator=(const NodeBlueprint&) = default;
    };
}
