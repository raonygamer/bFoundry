#pragma once

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace foundry::ui::scene
{
    /// Identifies a node across reuse of its index.
    ///
    /// NodeTree separates layout within a parent from transforms applied to that layout. See docs/ui-scenes.md.
    struct NodeID
    {
        /// Sentinel for missing nodes and links.
        static constexpr std::uint32_t NoIndex = std::numeric_limits<std::uint32_t>::max();

        std::uint32_t Index = NoIndex; ///< Slot in the issuing tree.
        std::uint32_t Generation = 0;  ///< Incarnation of the slot when this handle was acquired.

        /// Tests whether a handle carries an index.
        ///
        /// @return True for a nonempty handle, which still needs NodeTree::IsAlive before use.
        constexpr explicit operator bool() const noexcept
        {
            return Index != NoIndex;
        }

        /// Compares node identities within a tree.
        ///
        /// @return True for the same index and generation.
        constexpr bool operator==(const NodeID&) const noexcept = default;
    };

    /// A length along one axis of a node's slot.
    struct Length
    {
        /// Source of the requested length.
        enum class Mode : std::uint8_t
        {
            /// Value units.
            Fixed,
            /// What its parent has left for it.
            Fill,
            /// Use the intrinsic size requested by children or a sizing component.
            Fit,
            /// Value times what its parent has for it, from 0 to 1.
            Fraction
        };

        Mode Type = Mode::Fill; ///< Resolution rule for this axis.
        float Value = 0.f;      ///< Units for Fixed or share for Fraction.

        /// Requests an explicit size.
        ///
        /// @param units Size in parent units.
        /// @return A length independent of the available space.
        static constexpr Length Fixed(float units) noexcept
        {
            return { Mode::Fixed, units };
        }

        /// Requests remaining space.
        ///
        /// @return A length that uses the space inside the margin.
        static constexpr Length Fill() noexcept
        {
            return { Mode::Fill, 0.f };
        }

        /// Requests the content's measured size.
        ///
        /// @return A length following the intrinsic measurement.
        static constexpr Length Fit() noexcept
        {
            return { Mode::Fit, 0.f };
        }

        /// Requests a share of the full parent extent.
        ///
        /// @param share Fraction of the parent extent from zero to one.
        /// @return A proportional length.
        static constexpr Length Fraction(float share) noexcept
        {
            return { Mode::Fraction, share };
        }

        /// Evaluates the sizing rule before minimum and maximum limits.
        ///
        /// @param measured Content size for Fit.
        /// @param available Remaining space inside the margin for Fill.
        /// @param whole Parent extent before margins for Fraction.
        /// @return Requested extent in parent units.
        constexpr float Resolve(float measured, float available, float whole) const noexcept
        {
            switch (Type)
            {
            case Mode::Fixed:
                return Value;
            case Mode::Fit:
                return measured;
            case Mode::Fraction:
                return Value * whole;
            case Mode::Fill:
                break;
            }
            return available;
        }

        /// Compares sizing rules.
        ///
        /// @return True if both mode and stored value agree.
        constexpr bool operator==(const Length&) const noexcept = default;
    };

    /// Insets around a slot or its content.
    struct Edges
    {
        float Left = 0.f;   ///< Distance from the left edge.
        float Top = 0.f;    ///< Distance from the upper edge.
        float Right = 0.f;  ///< Distance from the right edge.
        float Bottom = 0.f; ///< Distance from the lower edge.

        /// Sets equal insets on every side.
        ///
        /// @param units Inset per edge.
        /// @return Four identical distances.
        static constexpr Edges All(float units) noexcept
        {
            return { units, units, units, units };
        }

        /// Computes the space taken by opposite edges.
        ///
        /// @return Combined horizontal and vertical insets.
        constexpr Point GetTotal() const noexcept
        {
            return { Left + Right, Top + Bottom };
        }

        /// Compares all four insets.
        ///
        /// @return True if each side matches.
        constexpr bool operator==(const Edges&) const noexcept = default;
    };

    /// Determines a node's slot within its parent using bounded dimensions, margins and alignment. Edits request
    /// layout up the ancestor chain.
    struct Layout
    {
        Length Width;  ///< Requested horizontal extent of the slot.
        Length Height; ///< Requested vertical extent of the slot.
        Point Minimum; ///< Lower bounds on both slot dimensions.
        /// Upper bounds on both slot dimensions.
        Point Maximum = { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity() };
        /// Around its slot, within what its parent has for it.
        Edges Margin;
        /// Inside its slot, around its children's.
        Edges Padding;
        /// Position within unused space from zero at top left through one half at centre to one at bottom right.
        Point Align;
        /// Exclude this child from the parent's measurement and regular arrangement. A stack overlays it inside
        /// the content box using its own size, margin and alignment.
        bool Absolute = false;

        /// Compares the inputs to placement.
        ///
        /// @return True when dimensions, bounds, insets, alignment and arrangement policy agree.
        constexpr bool operator==(const Layout&) const noexcept = default;
    };

    /// Changes the drawing of a laid-out node and its descendants without altering their slots.
    ///
    /// Scale and rotation act around the pivot. Opacity multiplies through the tree and a parent's colour
    /// adjustment follows its children's.
    struct Transform
    {
        /// From the slot's origin, in its parent's units.
        Point Translation;
        /// Horizontal and vertical multipliers about the pivot.
        Point Scale = { 1.f, 1.f };
        /// Clockwise angle in radians about the pivot.
        float Rotation = 0.f;
        /// The point of its slot it scales and rotates around, from 0 to 1 on each axis.
        Point Pivot = { 0.5f, 0.5f };
        float Opacity = 1.f;    ///< Alpha factor multiplied through the subtree.
        ColourTransform Colour; ///< RGB adjustment applied after each child's transform.
        /// Optional local clip from the slot origin for the whole subtree. Drawing intersects its transformed
        /// bounds with ancestor clips, using a bounding box under rotation. Empty clips suppress all drawing.
        std::optional<Rect> Clip;
        /// Draw the subtree after siblings on lower layers, preserving tree order within a layer and leaving
        /// layout order unchanged.
        std::int16_t Layer = 0;
        /// Draw this node and its children when visible. Hidden nodes still participate in layout.
        bool Visible = true;

        /// Checks the complete visual state.
        ///
        /// @return True when geometry, colour, opacity, clipping, layer and visibility match.
        constexpr bool operator==(const Transform&) const noexcept = default;
    };

    /// Defines child coordinates independently of the node's own slot. Arrangers such as CanvasScaler set the
    /// origin and scale for layout and drawing.
    struct ContentSpace
    {
        Point Offset;      ///< Origin of the child space in node units.
        float Scale = 1.f; ///< Number of node units per child unit.

        /// Compares child coordinate systems.
        ///
        /// @return True for identical origins and scales.
        constexpr bool operator==(const ContentSpace&) const noexcept = default;
    };

    /// Measures text in the same units and face used for drawing so nodes can fit their labels.
    class TextMeasure
    {
    public:
        /// Releases the concrete service through the measurement interface.
        virtual ~TextMeasure() = default;

        /// Measures one line before applying node transforms.
        ///
        /// @param text UTF-8 text.
        /// @param size Font size in layout units.
        /// @param font Font used to draw the line.
        /// @return Line width in the units of @p size.
        virtual float Width(std::string_view text, float size, TextFont font) const = 0;
        /// Measures the vertical band of capital letters.
        ///
        /// @param size Font size in layout units.
        /// @param font Font used for the measurement.
        /// @return Top offset and ink height in layout units.
        virtual CapitalBand Capitals(float size, TextFont font) const = 0;

    protected:
        /// Allows a concrete text provider to implement layout measurements.
        TextMeasure() = default;
        /// Allows derived providers to copy their stateless interface.
        TextMeasure(const TextMeasure&) = default;
        /// Preserves the destination's identity during derived assignment.
        ///
        /// @return The destination provider.
        TextMeasure& operator=(const TextMeasure&) = default;
    };

    /// Root canvas size, display density, user scale and optional text metrics for layout.
    struct Surface
    {
        Point Size;                ///< Canvas width and height assigned to the root.
        float PixelsPerUnit = 1.f; ///< Display pixels occupied by one root unit.
        float UIScale = 1.f;       ///< User multiplier for canvases following UI scale.
        /// Borrowed metrics service for the active surface, null without text measurement.
        const TextMeasure* Text = nullptr;

        /// Compares the inputs to surface-dependent layout.
        ///
        /// @return True when size, pixel density, UI scale and metrics provider match.
        constexpr bool operator==(const Surface&) const noexcept = default;
    };
}
