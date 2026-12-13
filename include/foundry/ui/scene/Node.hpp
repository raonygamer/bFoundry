#pragma once

#include <foundry/ui/scene/Geometry.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

// The plain data a node of a scene's tree has: how it is laid out in its parent, and how it
// is transformed from the slot that gives it. See NodeTree and docs/ui-scenes.md.
namespace foundry::ui::scene
{
    // A node of a NodeTree: its index, and which of the nodes that had that index it is, so
    // that a node destroyed is not taken for the one made in its place.
    struct NodeID
    {
        static constexpr std::uint32_t NoIndex = std::numeric_limits<std::uint32_t>::max();

        std::uint32_t Index = NoIndex;
        std::uint32_t Generation = 0;

        constexpr explicit operator bool() const noexcept
        {
            return Index != NoIndex;
        }

        constexpr bool operator==(const NodeID&) const noexcept = default;
    };

    // A length along one axis of a node's slot.
    struct Length
    {
        enum class Mode : std::uint8_t
        {
            // Value units.
            Fixed,
            // What its parent has left for it.
            Fill,
            // What its content measures: its children's, or what its components set.
            Fit,
            // Value times what its parent has for it, from 0 to 1.
            Fraction
        };

        Mode Type = Mode::Fill;
        float Value = 0.f;

        static constexpr Length Fixed(float units) noexcept
        {
            return { Mode::Fixed, units };
        }

        static constexpr Length Fill() noexcept
        {
            return { Mode::Fill, 0.f };
        }

        static constexpr Length Fit() noexcept
        {
            return { Mode::Fit, 0.f };
        }

        static constexpr Length Fraction(float share) noexcept
        {
            return { Mode::Fraction, share };
        }

        // What it takes along its axis: of available, what its parent has for it there inside
        // its margin, where it fills; of whole, all its parent has, where it is a fraction.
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

        constexpr bool operator==(const Length&) const noexcept = default;
    };

    struct Edges
    {
        float Left = 0.f;
        float Top = 0.f;
        float Right = 0.f;
        float Bottom = 0.f;

        static constexpr Edges All(float units) noexcept
        {
            return { units, units, units, units };
        }

        constexpr Point GetTotal() const noexcept
        {
            return { Left + Right, Top + Bottom };
        }

        constexpr bool operator==(const Edges&) const noexcept = default;
    };

    // How a node takes its slot from its parent: its size, within its bounds, inside its
    // margin, and where it sits in what its parent has for it. Changing it lays the tree out
    // again, as far up as sizes change.
    struct Layout
    {
        Length Width;
        Length Height;
        Point Minimum;
        Point Maximum = { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity() };
        // Around its slot, within what its parent has for it.
        Edges Margin;
        // Inside its slot, around its children's.
        Edges Padding;
        // Where its slot sits in what its parent has for it, from 0 to 1 on each axis: the
        // top left, the centre or the bottom right.
        Point Align;
        // Out of its parent's arrangement: a stack lays it out apart from the rest, as a node
        // without an arranging component places its children, by its own size, margin and
        // align within the parent's content, and the parent does not measure it.
        bool Absolute = false;

        constexpr bool operator==(const Layout&) const noexcept = default;
    };

    // How a node is drawn from its slot, which it never changes: moved, scaled and rotated
    // around its pivot, its colours transformed, and faded. Its children inherit it, opacity
    // multiplying down and the colour transform applying after theirs.
    struct Transform
    {
        // From the slot's origin, in its parent's units.
        Point Translation;
        // On each axis.
        Point Scale = { 1.f, 1.f };
        // In radians.
        float Rotation = 0.f;
        // The point of its slot it scales and rotates around, from 0 to 1 on each axis.
        Point Pivot = { 0.5f, 0.5f };
        float Opacity = 1.f;
        ColourTransform Colour;
        // Where set, what it and its children draw is cut to it, in its own units, from its
        // slot's origin: within its parents' clips, and to the box around it where it is
        // drawn rotated. Neither it nor its children are drawn where it is empty.
        std::optional<Rect> Clip;
        // Where it is drawn among its siblings, with its children: after those of lower
        // layers, before those of higher, in the tree's order within one. Its place in the
        // tree, which layout follows, stays as it is.
        std::int16_t Layer = 0;
        // A hidden node and its children are not drawn; they are still laid out.
        bool Visible = true;

        constexpr bool operator==(const Transform&) const noexcept = default;
    };

    // The units a node's children are laid out and drawn in, where they are not its own:
    // their origin in its units, and how many of its units one of theirs is. Set by a
    // component that starts a space of its own, as a CanvasScaler does; it never changes the
    // node's own slot.
    struct ContentSpace
    {
        Point Offset;
        float Scale = 1.f;

        constexpr bool operator==(const ContentSpace&) const noexcept = default;
    };

    // Measures text as it will be drawn, in the units of size: for the components that fit
    // their text, as a scene's tree is laid out.
    class TextMeasure
    {
    public:
        virtual ~TextMeasure() = default;

        virtual float Width(std::string_view text, float size, TextFont font) const = 0;
        virtual CapitalBand Capitals(float size, TextFont font) const = 0;

    protected:
        TextMeasure() = default;
        TextMeasure(const TextMeasure&) = default;
        TextMeasure& operator=(const TextMeasure&) = default;
    };

    // What a tree is shown on: its root's size, in the units the scene draws in, how many of
    // the display's pixels one of those units is, and the user's UI SCALE, by which a canvas
    // scaler shrinks or grows its canvas's units, and what measures its text, none where
    // nothing draws it.
    struct Surface
    {
        Point Size;
        float PixelsPerUnit = 1.f;
        float UIScale = 1.f;
        const TextMeasure* Text = nullptr;

        constexpr bool operator==(const Surface&) const noexcept = default;
    };
}
