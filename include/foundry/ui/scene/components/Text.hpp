#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <string>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    // A line of text, UTF-8, in its node's slot: Size high, in the node's units, in Font,
    // placed by Align from the slot's top left (0) to its bottom right (1). Its node fits
    // the text as measured, and is laid out again as it is edited. One line: it does not
    // wrap.
    struct FOUNDRY_API Text
    {
        std::string Value;
        float Size = 32.f;
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        Point Align;
        bool Shadow = false;
        // The title-memory address of a font of the game's, or 0 for the 2D drawing's own.
        GameFont Font = 0;

        Point contentSize(const NodeTree& tree) const;
        void draw(Painter& painter, Point size) const;
    };
}
