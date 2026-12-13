#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/NodeBlueprint.hpp>

#include <cstdint>
#include <optional>

namespace foundry::ui::scene
{
    /// The front end's rulers, from the movies' common movie, which frame their pages at the sides.
    enum class RulerType : std::uint8_t
    {
        /// Right-hand ruler_ line 2 with two strips, a bar and ticks moving up one spacing every ten frames.
        Line,
        /// Left-hand Rolling number& bar with a wider rail, one 60% strip, two top squares and ticks moving down
        /// one spacing every twenty frames.
        RollingBar,
        /// Core's Ruler_Line1 on the confirmation page, matching the rolling bar without the squares.
        PlainBar
    };

    /// Constructs a side ruler around a movable point with coloured pieces, scrolling ticks and an outward
    /// curtain of roughly 1000 by 600 movie units.
    ///
    /// The layout mirrors artwork placed opposite its authored side. Pages align selectors with the inward rail
    /// edge.
    struct FOUNDRY_API RulerBlueprint final : NodeBlueprint
    {
        /// Edge of the page occupied by the ruler.
        enum class Side : std::uint8_t
        {
            /// Stand on the left with the curtain extending leftward.
            Left,
            Right ///< Stand on the right with the curtain extending rightward.
        };

        RulerType Type = RulerType::Line; ///< Movie design supplying the rail geometry and tick timing.
        /// Where unset, the side its type stands on.
        std::optional<Side> Standing;
        /// Colour applied to strips, bar, squares and ticks.
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        /// Background colour extending away from the page.
        Colour Curtain = RGBA(9, 16, 16, 217);
        bool Scrolls = true; ///< Whether to loop the tick animation.
        /// Distance from the curtain-facing rail edge to the content column. The selector line runs from that
        /// edge to its box.
        float ContentInset = 30.f;

        /// Locates the inner edge of the curtain.
        ///
        /// @return Horizontal offset facing the page from the ruler origin.
        float GetCurtainEdge() const noexcept;
        /// Locates the bar edge on the curtain side.
        ///
        /// @return Horizontal offset from the ruler origin.
        float GetRailBack() const noexcept;
        /// Positions the page column over the curtain.
        ///
        /// @return Rail back offset shifted toward the curtain by ContentInset.
        float GetContentEdge() const noexcept;
        /// Resolves the bar for the chosen side.
        ///
        /// @return Bar rectangle relative to the origin, mirrored when needed.
        Rect GetRail() const noexcept;
        /// Locates the bar edge facing the page.
        ///
        /// @return Horizontal offset used to align the selector.
        float GetRailEdge() const noexcept;

        /// Builds a ruler with its curtain, pieces and optionally scrolling ticks.
        ///
        /// @param tree Tree receiving the parts.
        /// @param parent Node to append the ruler to.
        /// @return Zero-size origin node carrying the ruler.
        NodeID Construct(NodeTree& tree, NodeID parent) const override;
    };
}
