#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <functional>

namespace foundry::ui::scene
{
    /// Makes a shown, enabled node eligible for focus and activation by Confirm or click.
    ///
    /// Explicit direction links override the nearest-node search.
    ///
    /// @note Callbacks run on the title's thread and may change the tree, focus or stack.
    struct FOUNDRY_API Selectable
    {
        std::function<void()> OnSelect; ///< Runs on activation while focused.
        std::function<void()> OnFocus;  ///< Runs when the node gains focus.
        std::function<void()> OnBlur;   ///< Runs when the node loses focus.
        NodeID Up;                      ///< Explicit destination above, empty for spatial navigation.
        NodeID Down;                    ///< Explicit destination below, empty for spatial navigation.
        NodeID Left;                    ///< Explicit destination to the left, empty for spatial navigation.
        NodeID Right;                   ///< Explicit destination to the right, empty for spatial navigation.
        bool Enabled = true;            ///< Whether the node can currently receive focus and selection.
    };
}
