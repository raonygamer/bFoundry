#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <functional>

namespace foundry::ui::scene
{
    // Makes its node one the scene's focus can be on, and that Confirm or a click selects.
    // Its node takes the focus while shown and enabled. Up, Down, Left and Right name the
    // node the focus moves to that way, in place of the nearest one there.
    //
    // The functions run on the title's thread, as the scene's update does; they may change
    // the tree, the focus or the stack.
    struct FOUNDRY_API Selectable
    {
        std::function<void()> OnSelect;
        std::function<void()> OnFocus;
        std::function<void()> OnBlur;
        NodeID Up;
        NodeID Down;
        NodeID Left;
        NodeID Right;
        bool Enabled = true;
    };
}
