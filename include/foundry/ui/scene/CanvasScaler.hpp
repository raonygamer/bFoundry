#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    class NodeTree;

    // Starts a canvas: its node's children are laid out and drawn in canvas units, of which
    // its node's slot holds a number that its mode sets from the slot and the display's
    // pixels, the slot's shape and not the display's deciding. On the root, or on any node
    // that starts a canvas of its own. The user's UI SCALE shrinks or grows the units, so
    // that more or fewer of them fit: at 0.8, a canvas 1080 high is 1350 high. Its node takes
    // its slot from its layout, filling its parent's unless that says otherwise; its children
    // are placed in the canvas each by its own layout.
    //
    // The canvas's size is its node's children's units across its slot (contentSpace's Scale
    // into the slot's size), and a canvas unit is unitPixels of a child's pixels. A window
    // resized keeps the canvas's size and lays nothing out, other than in Pixels mode.
    struct FOUNDRY_API CanvasScaler
    {
        enum class Mode : std::uint8_t
        {
            // Reference's height, its width following the slot's shape; below MinimumAspect,
            // as wide as Reference's height at MinimumAspect, its height following.
            MatchHeight,
            // Reference's width, its height following the slot's shape.
            MatchWidth,
            // Reference at least, grown across or down to the slot's shape.
            Expand,
            // Reference exactly, whatever UI SCALE, centred in the slot and fitted to it.
            Fixed,
            // One unit a pixel, at a UI SCALE of 1.
            Pixels
        };

        static constexpr bool FollowsSurface = true;

        Mode Scaling = Mode::MatchHeight;
        Point Reference = { 1920.f, 1080.f };
        // Width over height: 4:3.
        float MinimumAspect = 4.f / 3.f;
        // Whether UI SCALE shrinks or grows its units. A canvas that fills a parent canvas
        // keeps its units the display's size where this is off, whatever its parent does;
        // one of a size of its own already follows its parent's units, and has it off.
        bool FollowsUIScale = true;

        // Takes the slot it is given: it measures nothing.
        Point measure(const NodeTree& tree, NodeID node) const;
        void arrange(NodeTree& tree, NodeID node, Rect content) const;
    };
}
