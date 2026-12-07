#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/NodeBlueprint.hpp>
#include <foundry/ui/scene/components/RulerTicks.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    // The front end's ruler, which frames its pages at the sides, as the movies' "ruler_ line
    // 2" draws it, and mirrored for the other side: a bar, ticks scrolling beside it, and a
    // dark curtain hanging out from it past the display's edge. Its node is a point, at the
    // bar's inner edge and its middle, which the page moves; the rest stands out from it on
    // its side. Its measures are the movie's, in its units.
    struct FOUNDRY_API RulerBlueprint final : NodeBlueprint
    {
        enum class Side : std::uint8_t
        {
            Left,
            Right
        };

        Side Standing = Side::Right;
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        Colour Curtain = rgba(16, 16, 9, 217);
        float BarWidth = 5.f;
        float BarHeight = 491.f;
        // Where the curtain starts, out from the point, and how far it reaches out, and up and
        // down: past the display's edges at any UI SCALE.
        float CurtainGap = 3.955f;
        float CurtainReach = 2000.f;
        // Where the ticks start, out from the point, and how far down they run.
        float TicksGap = 3.1f;
        float TicksHeight = 560.f;
        RulerTicks Ticks;
        // How long the ticks take to scroll one spacing, looped: up on the right, down on the
        // left; 0 holds them still.
        float ScrollSeconds = 1.f / 3.f;

        NodeID construct(NodeTree& tree, NodeID parent) const override;
    };
}
