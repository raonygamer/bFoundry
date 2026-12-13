#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <string>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    // Text, UTF-8, in its node's slot: Size high, in the node's units, in Font, placed by
    // Align from the slot's top left (0) to its bottom right (1). Its node fits the text as
    // measured, and is laid out again as it is edited. One line, unless it wraps.
    struct FOUNDRY_API Text
    {
        std::string Value = {};
        float Size = 32.f;
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        Point Align = {};
        bool Shadow = false;
        // A font of the game's, by its title-memory address, 0 for the 2D drawing's own, or one
        // of the runtime's.
        TextFont Font = {};
        // Where above 0, it wraps as the game lays out a movie's wrapping field (0xD7760):
        // it breaks lines at line feeds and between words to fit this width, in the node's
        // units, a word wider than it alone on its line; the lines are Size apart, each
        // placed across the width by Align.X; carriage returns are left out. Its node is
        // this wide.
        float WrapWidth = 0.f;
        // Where above 0, the lines whose top falls below it are not drawn, as a field's
        // height cuts them.
        float MaxHeight = 0.f;
        // One line whose node is as high as its capitals (CapitalBand), which fill it: laid
        // out by them, as beside a glyph centred on them. Not with WrapWidth.
        bool Capitals = false;

        Point ContentSize(const NodeTree& tree) const;
        void Draw(Painter& painter, Point size) const;
    };
}
