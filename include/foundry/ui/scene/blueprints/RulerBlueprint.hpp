#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/NodeBlueprint.hpp>

#include <cstdint>
#include <optional>

namespace foundry::ui::scene
{
    // The front end's rulers, from the movies' common movie, which frame their pages at the
    // sides.
    enum class RulerType : std::uint8_t
    {
        // "ruler_ line 2", on the right: two side strips, a bar, and ticks scrolling up, a
        // spacing every 10 frames.
        Line,
        // "Rolling number& bar", on the left: a wider bar, one side strip at 60%, two small
        // squares near its top, and ticks scrolling down, a spacing every 20 frames.
        RollingBar,
        // Core's "Ruler_Line1", on the left, as the confirmation has it: the Rolling number&
        // bar without its squares.
        PlainBar
    };

    // A ruler of the front end's, as its movie draws it: its pieces in their colour, its
    // ticks scrolling as the movie keys them, and a dark curtain, 1000 by 600, hanging out
    // from it on its side. Its node is a point, the movie's origin for it, which the page
    // moves; the rest stands around it in its units. Mirrored where it stands on the side
    // its type does not. A page lays it out by its rail, its bar, whose edge facing the page
    // the page's selectors run to.
    struct FOUNDRY_API RulerBlueprint final : NodeBlueprint
    {
        enum class Side : std::uint8_t
        {
            Left,
            Right
        };

        RulerType Type = RulerType::Line;
        // Where unset, the side its type stands on.
        std::optional<Side> Standing;
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        Colour Curtain = RGBA(9, 16, 16, 217);
        bool Scrolls = true;
        // How far in from its rail's back, the rail's edge on its curtain's side, what it
        // frames on its curtain stands: a page's column. A selector's line runs from the
        // rail's back to its box.
        float ContentInset = 30.f;

        // Where its curtain starts across from its point: the edge that faces the page.
        float GetCurtainEdge() const noexcept;
        // Where its rail's edge on its curtain's side stands across from its point.
        float GetRailBack() const noexcept;
        // Where what it frames on its curtain starts across from its point: ContentInset in
        // from its rail's back.
        float GetContentEdge() const noexcept;
        // Its rail, its bar, from its point.
        Rect GetRail() const noexcept;
        // Where its rail's edge that faces the page stands across from its point.
        float GetRailEdge() const noexcept;

        NodeID Construct(NodeTree& tree, NodeID parent) const override;
    };
}
