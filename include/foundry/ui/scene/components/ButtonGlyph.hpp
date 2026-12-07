#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <string>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    // A button's glyph as the device in use shows it (ButtonGlyphs): the controller's own
    // button, or Key's while the keyboard is used, its ink centred in a box of its Natural
    // size, centred in its node's slot. Its node fits its Natural size. Follows the device
    // without its scene doing anything.
    struct FOUNDRY_API ButtonGlyph
    {
        // By the console's controller's order: 0 confirm, 1 back, 8 the pad's up, which
        // shows as up and down, 12 start.
        std::int32_t Button = 0;
        // As "K:ENTER".
        std::string Key;
        Point Natural = { 20.f, 20.f };
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };

        Point contentSize(const NodeTree& tree) const;
        void draw(Painter& painter, Point size) const;
    };
}
