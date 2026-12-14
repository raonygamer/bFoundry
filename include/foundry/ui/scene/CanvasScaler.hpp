#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <cstdint>

namespace foundry::ui::scene
{
    class NodeTree;

    /// Establishes child canvas units inside a root or nested node's assigned slot.
    ///
    /// The slot's aspect determines the fit. Children use their own layouts in the resulting coordinate system.
    /// UI SCALE changes the number of units that fit. At 0.8 a canvas normally 1080 units high fits 1350. Divide
    /// the slot dimensions by ContentSpace::Scale to obtain the canvas extent. UnitPixels on a child gives the
    /// physical size of each unit.
    ///
    /// At a fixed aspect, resizing the window preserves the logical dimensions outside Pixels mode.
    struct FOUNDRY_API CanvasScaler
    {
        /// Rule relating child coordinates to the available content rectangle.
        enum class Mode : std::uint8_t
        {
            /// Match the reference height and derive width from aspect. Below MinimumAspect hold width at the
            /// reference height times MinimumAspect and expand vertically.
            MatchHeight,
            /// Reference's width, its height following the slot's shape.
            MatchWidth,
            /// Reference at least, grown across or down to the slot's shape.
            Expand,
            /// Reference exactly, whatever UI SCALE, centred in the slot and fitted to it.
            Fixed,
            /// One unit a pixel, at a UI SCALE of 1.
            Pixels,
            /// Scale the parent's units by UI SCALE, stopping when Reference just fits. Extra space remains
            /// available for layout around the content.
            Bounded,
            /// As Bounded, reserving at least the measured extent of every child in the overlay.
            FitContent
        };

        static constexpr bool FollowsSurface = true; ///< Requests layout when the display or UI scale changes.

        Mode Scaling = Mode::MatchHeight; ///< Policy for fitting the canvas to its slot.
        /// Positive design width and height in canvas units.
        Point Reference = { 1920.f, 1080.f };
        /// Narrowest aspect kept by MatchHeight before expanding vertically.
        float MinimumAspect = 4.f / 3.f;
        /// Apply UI SCALE when computing the canvas units. Turn off for an independently sized canvas already
        /// following parent units, or to maintain display-relative size when filling a scaled canvas.
        bool FollowsUIScale = true;

        /// Accepts the parent allocation without measuring children.
        ///
        /// @param tree Containing tree.
        /// @param node Canvas owner.
        /// @return Zero intrinsic size.
        Point Measure(const NodeTree& tree, NodeID node) const;
        /// Establishes child coordinates and overlays the children, using an empty area for nonpositive
        /// dimensions.
        ///
        /// @param tree Tree receiving the new content space.
        /// @param node Owner of this scaler.
        /// @param content Slot interior after padding.
        void Arrange(NodeTree& tree, NodeID node, Rect content) const;
    };
}
