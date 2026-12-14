#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Node.hpp>

namespace foundry::ui::scene
{
    class NodeTree;
    class Scene;
    class SceneInput;

    /// Tests a visible node in the last arranged tree, including ancestor clips and transforms.
    ///
    /// @param tree Scene containing the node.
    /// @param node Slot to test.
    /// @param point Canvas position from SceneInput.
    /// @return Whether the pointer falls inside the visible bounds.
    FOUNDRY_API bool HitTest(const NodeTree& tree, NodeID node, Point point) noexcept;

    /// Handles Back, focus movement, pointer hits and confirmation after the scene's update.
    ///
    /// @param scene Scene whose nodes are already laid out and transformed for hit testing.
    /// @param input Remaining frame input, consumed as commands and hits are handled.
    /// @see docs/ui-scenes.md, Focus and pointer
    FOUNDRY_API void Navigate(Scene& scene, SceneInput& input);
}
