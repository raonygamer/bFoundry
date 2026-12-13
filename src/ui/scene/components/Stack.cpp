#include <foundry/ui/scene/components/Stack.hpp>

#include <foundry/ui/scene/NodeTree.hpp>

#include <algorithm>

namespace foundry::ui::scene
{
    static_assert(ArrangingComponent<Stack>, "Stack must arrange its node's children: NodeTree finds it by these member functions' names");

    namespace
    {
        /// Projects points, dimensions and insets onto the stack's main and cross axes.
        struct Axes
        {
            bool Horizontal; ///< Whether the stack advances on the X axis.

            /// Projects a point onto the stacking direction.
            ///
            /// @param point Position or size in node units.
            /// @return Main-axis coordinate.
            float Along(Point point) const noexcept
            {
                return Horizontal ? point.X : point.Y;
            }

            /// Projects a point across the stacking direction.
            ///
            /// @param point Position or size in node units.
            /// @return Cross-axis coordinate.
            float Across(Point point) const noexcept
            {
                return Horizontal ? point.Y : point.X;
            }

            /// Selects the sizing rule along the stack.
            ///
            /// @param layout Child's size rules.
            /// @return Borrowed width for horizontal stacks or height for vertical stacks.
            const Length& Along(const Layout& layout) const noexcept
            {
                return Horizontal ? layout.Width : layout.Height;
            }

            /// Selects the perpendicular sizing rule.
            ///
            /// @param layout Child's size rules.
            /// @return Borrowed height for horizontal stacks or width for vertical stacks.
            const Length& Across(const Layout& layout) const noexcept
            {
                return Horizontal ? layout.Height : layout.Width;
            }

            /// Reads the leading margin along the stack.
            ///
            /// @param edges Child's margins.
            /// @return Left or top margin.
            float Before(const Edges& edges) const noexcept
            {
                return Horizontal ? edges.Left : edges.Top;
            }

            /// Reads the trailing margin along the stack.
            ///
            /// @param edges Child's margins.
            /// @return Right or bottom margin.
            float After(const Edges& edges) const noexcept
            {
                return Horizontal ? edges.Right : edges.Bottom;
            }

            /// Reads the leading margin across the stack.
            ///
            /// @param edges Child's margins.
            /// @return Top or left margin.
            float Beside(const Edges& edges) const noexcept
            {
                return Horizontal ? edges.Top : edges.Left;
            }

            /// Reads the trailing margin across the stack.
            ///
            /// @param edges Child's margins.
            /// @return Bottom or right margin.
            float BesideAfter(const Edges& edges) const noexcept
            {
                return Horizontal ? edges.Bottom : edges.Right;
            }

            /// Restores Cartesian component order.
            ///
            /// @param along Main-axis extent.
            /// @param across Cross-axis extent.
            /// @return Coordinates in node space.
            Point MakePoint(float along, float across) const noexcept
            {
                return Horizontal ? Point{ along, across } : Point{ across, along };
            }
        };

        /// Applies the child's dimension limits.
        ///
        /// @param value Resolved size.
        /// @param minimum Smallest permitted size.
        /// @param maximum Largest permitted size.
        /// @return Bounded length, with the minimum taking precedence on conflict.
        float Clamped(float value, float minimum, float maximum) noexcept
        {
            return std::max(std::min(value, maximum), minimum);
        }

        /// Resolves a filling child's relative share.
        ///
        /// @param length Fill rule to inspect.
        /// @return Positive weight or one for a nonpositive value.
        float Weight(const Length& length) noexcept
        {
            return length.Value > 0.f ? length.Value : 1.f;
        }
    }

    Point Stack::Measure(const NodeTree& tree, NodeID node) const
    {
        const Axes axes = { Direction == Axis::Horizontal };
        float along = 0.f;
        float across = 0.f;
        bool first = true;
        for (NodeID child = tree.FirstChild(node); child; child = tree.NextSibling(child))
        {
            if (tree.GetLayout(child).Absolute)
            {
                continue;
            }
            const Edges& margin = tree.GetLayout(child).Margin;
            const Point measured = tree.Measured(child);
            along += axes.Along(measured) + axes.Before(margin) + axes.After(margin) + (first ? 0.f : Spacing);
            across = std::max(across, axes.Across(measured) + axes.Beside(margin) + axes.BesideAfter(margin));
            first = false;
        }
        return axes.MakePoint(along, across);
    }

    void Stack::Arrange(NodeTree& tree, NodeID node, Rect content) const
    {
        const Axes axes = { Direction == Axis::Horizontal };
        const float whole = axes.Along(content.GetSize());
        const float wholeAcross = axes.Across(content.GetSize());
        // What the lengths that do not fill take, the fills' weights, and the rest.
        float taken = 0.f;
        float weights = 0.f;
        bool first = true;
        for (NodeID child = tree.FirstChild(node); child; child = tree.NextSibling(child))
        {
            const Layout& layout = tree.GetLayout(child);
            if (layout.Absolute)
            {
                continue;
            }
            const Length& length = axes.Along(layout);
            taken += axes.Before(layout.Margin) + axes.After(layout.Margin) + (first ? 0.f : Spacing);
            if (length.Type == Length::Mode::Fill)
            {
                weights += Weight(length);
            }
            else
            {
                taken += Clamped(length.Resolve(axes.Along(tree.Measured(child)), 0.f, whole), axes.Along(layout.Minimum), axes.Along(layout.Maximum));
            }
            first = false;
        }
        const float rest = std::max(whole - taken, 0.f);
        const auto lengthOf = [&](NodeID child)
        {
            const Layout& layout = tree.GetLayout(child);
            const Length& length = axes.Along(layout);
            const float wanted = length.Type == Length::Mode::Fill ? rest * Weight(length) / weights : length.Resolve(axes.Along(tree.Measured(child)), 0.f, whole);
            return std::max(Clamped(wanted, axes.Along(layout.Minimum), axes.Along(layout.Maximum)), 0.f);
        };
        // Where fills are held by their maximum, the rest is left over, as where none fill.
        float used = 0.f;
        first = true;
        for (NodeID child = tree.FirstChild(node); child; child = tree.NextSibling(child))
        {
            if (tree.GetLayout(child).Absolute)
            {
                continue;
            }
            const Edges& margin = tree.GetLayout(child).Margin;
            used += lengthOf(child) + axes.Before(margin) + axes.After(margin) + (first ? 0.f : Spacing);
            first = false;
        }
        float at = axes.Along(content.GetOrigin()) + Justify * std::max(whole - used, 0.f);
        for (NodeID child = tree.FirstChild(node); child; child = tree.NextSibling(child))
        {
            const Layout& layout = tree.GetLayout(child);
            if (layout.Absolute)
            {
                continue;
            }
            const float length = lengthOf(child);
            const float available = std::max(wholeAcross - axes.Beside(layout.Margin) - axes.BesideAfter(layout.Margin), 0.f);
            const float breadth = std::max(Clamped(axes.Across(layout).Resolve(axes.Across(tree.Measured(child)), available, wholeAcross), axes.Across(layout.Minimum), axes.Across(layout.Maximum)), 0.f);
            const float side = axes.Across(content.GetOrigin()) + axes.Beside(layout.Margin) + axes.Across(layout.Align) * (available - breadth);
            at += axes.Before(layout.Margin);
            const Point origin = axes.MakePoint(at, side);
            const Point size = axes.MakePoint(length, breadth);
            tree.Place(child, { origin.X, origin.Y, size.X, size.Y });
            at += length + axes.After(layout.Margin) + Spacing;
        }
        tree.OverlayAbsolute(node, content);
    }
}
