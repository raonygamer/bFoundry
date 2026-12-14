#include <foundry/ui/scene/CanvasScaler.hpp>

#include <foundry/ui/scene/NodeTree.hpp>

#include <algorithm>

namespace foundry::ui::scene
{
    Point CanvasScaler::Measure(const NodeTree&, NodeID) const
    {
        return {};
    }

    void CanvasScaler::Arrange(NodeTree& tree, NodeID node, Rect content) const
    {
        const Point slot = content.GetSize();
        if (slot.X <= 0.f || slot.Y <= 0.f || Reference.X <= 0.f || Reference.Y <= 0.f)
        {
            tree.SetContentSpace(node, { .Offset = content.GetOrigin() });
            tree.Overlay(node, {});
            return;
        }
        const float uiScale = FollowsUIScale ? std::max(tree.GetSurface().UIScale, 0.01f) : 1.f;
        // Its units in a canvas unit.
        float scale = 1.f;
        Point offset;
        Point canvas;
        switch (Scaling)
        {
        case Mode::MatchHeight:
            scale = slot.X >= slot.Y * MinimumAspect ? slot.Y * uiScale / Reference.Y : slot.X * uiScale / (Reference.Y * MinimumAspect);
            break;
        case Mode::MatchWidth:
            scale = slot.X * uiScale / Reference.X;
            break;
        case Mode::Expand:
            scale = std::min(slot.X / Reference.X, slot.Y / Reference.Y) * uiScale;
            break;
        case Mode::Fixed:
            scale = std::min(slot.X / Reference.X, slot.Y / Reference.Y);
            canvas = Reference;
            offset = (slot - Reference * scale) * 0.5f;
            break;
        case Mode::Pixels:
            scale = uiScale / std::max(tree.UnitPixels(node), 1e-6f);
            break;
        case Mode::Bounded:
        case Mode::FitContent: {
            Point minimum = Reference;
            if (Scaling == Mode::FitContent)
            {
                for (NodeID child = tree.FirstChild(node); child; child = tree.NextSibling(child))
                {
                    const Layout& layout = tree.GetLayout(child);
                    if (!layout.Absolute)
                    {
                        const Point size = tree.Measured(child) + layout.Margin.GetTotal();
                        minimum.X = std::max(minimum.X, size.X);
                        minimum.Y = std::max(minimum.Y, size.Y);
                    }
                }
            }
            scale = std::min({ uiScale, slot.X / minimum.X, slot.Y / minimum.Y });
            break;
        }
        }
        if (Scaling != Mode::Fixed)
        {
            canvas = slot * (1.f / scale);
        }
        tree.SetContentSpace(node, { .Offset = content.GetOrigin() + offset, .Scale = scale });
        tree.Overlay(node, { 0.f, 0.f, canvas.X, canvas.Y });
    }
}
