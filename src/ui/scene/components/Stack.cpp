#include <foundry/ui/scene/components/Stack.hpp>

#include <foundry/ui/scene/NodeTree.hpp>

#include <algorithm>

namespace foundry::ui::scene
{
    namespace
    {
        // A point, rectangle, length or edges by the stack's axis: along it, then across.
        struct Axes
        {
            bool Across;

            float along(Point point) const noexcept
            {
                return Across ? point.X : point.Y;
            }

            float across(Point point) const noexcept
            {
                return Across ? point.Y : point.X;
            }

            const Length& along(const Layout& layout) const noexcept
            {
                return Across ? layout.Width : layout.Height;
            }

            const Length& across(const Layout& layout) const noexcept
            {
                return Across ? layout.Height : layout.Width;
            }

            float before(const Edges& edges) const noexcept
            {
                return Across ? edges.Left : edges.Top;
            }

            float after(const Edges& edges) const noexcept
            {
                return Across ? edges.Right : edges.Bottom;
            }

            float beside(const Edges& edges) const noexcept
            {
                return Across ? edges.Top : edges.Left;
            }

            float besideAfter(const Edges& edges) const noexcept
            {
                return Across ? edges.Bottom : edges.Right;
            }

            Point point(float along, float across) const noexcept
            {
                return Across ? Point{ along, across } : Point{ across, along };
            }
        };

        float clamped(float value, float minimum, float maximum) noexcept
        {
            return std::max(std::min(value, maximum), minimum);
        }

        float weight(const Length& length) noexcept
        {
            return length.Value > 0.f ? length.Value : 1.f;
        }
    }

    Point Stack::measure(const NodeTree& tree, NodeID node) const
    {
        const Axes axes = { Direction == Axis::Horizontal };
        float along = 0.f;
        float across = 0.f;
        bool first = true;
        for (NodeID child = tree.firstChild(node); child; child = tree.nextSibling(child))
        {
            if (tree.layout(child).Absolute)
            {
                continue;
            }
            const Edges& margin = tree.layout(child).Margin;
            const Point measured = tree.measured(child);
            along += axes.along(measured) + axes.before(margin) + axes.after(margin) + (first ? 0.f : Spacing);
            across = std::max(across, axes.across(measured) + axes.beside(margin) + axes.besideAfter(margin));
            first = false;
        }
        return axes.point(along, across);
    }

    void Stack::arrange(NodeTree& tree, NodeID node, Rect content) const
    {
        const Axes axes = { Direction == Axis::Horizontal };
        const float whole = axes.along(content.size());
        const float wholeAcross = axes.across(content.size());
        // What the lengths that do not fill take, the fills' weights, and the rest.
        float taken = 0.f;
        float weights = 0.f;
        bool first = true;
        for (NodeID child = tree.firstChild(node); child; child = tree.nextSibling(child))
        {
            const Layout& layout = tree.layout(child);
            if (layout.Absolute)
            {
                continue;
            }
            const Length& length = axes.along(layout);
            taken += axes.before(layout.Margin) + axes.after(layout.Margin) + (first ? 0.f : Spacing);
            if (length.Type == Length::Mode::Fill)
            {
                weights += weight(length);
            }
            else
            {
                taken += clamped(length.resolve(axes.along(tree.measured(child)), 0.f, whole), axes.along(layout.Minimum), axes.along(layout.Maximum));
            }
            first = false;
        }
        const float rest = std::max(whole - taken, 0.f);
        const auto lengthOf = [&](NodeID child)
        {
            const Layout& layout = tree.layout(child);
            const Length& length = axes.along(layout);
            const float wanted = length.Type == Length::Mode::Fill ? rest * weight(length) / weights : length.resolve(axes.along(tree.measured(child)), 0.f, whole);
            return std::max(clamped(wanted, axes.along(layout.Minimum), axes.along(layout.Maximum)), 0.f);
        };
        // Where fills are held by their maximum, the rest is left over, as where none fill.
        float used = 0.f;
        first = true;
        for (NodeID child = tree.firstChild(node); child; child = tree.nextSibling(child))
        {
            if (tree.layout(child).Absolute)
            {
                continue;
            }
            const Edges& margin = tree.layout(child).Margin;
            used += lengthOf(child) + axes.before(margin) + axes.after(margin) + (first ? 0.f : Spacing);
            first = false;
        }
        float at = axes.along(content.origin()) + Justify * std::max(whole - used, 0.f);
        for (NodeID child = tree.firstChild(node); child; child = tree.nextSibling(child))
        {
            const Layout& layout = tree.layout(child);
            if (layout.Absolute)
            {
                continue;
            }
            const float length = lengthOf(child);
            const float available = std::max(wholeAcross - axes.beside(layout.Margin) - axes.besideAfter(layout.Margin), 0.f);
            const float breadth = std::max(clamped(axes.across(layout).resolve(axes.across(tree.measured(child)), available, wholeAcross), axes.across(layout.Minimum), axes.across(layout.Maximum)), 0.f);
            const float side = axes.across(content.origin()) + axes.beside(layout.Margin) + axes.across(layout.Align) * (available - breadth);
            at += axes.before(layout.Margin);
            const Point origin = axes.point(at, side);
            const Point size = axes.point(length, breadth);
            tree.place(child, { origin.X, origin.Y, size.X, size.Y });
            at += length + axes.after(layout.Margin) + Spacing;
        }
        tree.overlayAbsolute(node, content);
    }
}
