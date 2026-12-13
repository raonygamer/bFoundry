#include <foundry/ui/scene/NodeTree.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>

namespace foundry::ui::scene
{
    namespace
    {
        constexpr std::uint32_t RootIndex = 0; ///< Permanent slot occupied by the root.

        /// Bounds a requested dimension.
        ///
        /// @param value Requested extent.
        /// @param minimum Lower limit.
        /// @param maximum Upper limit.
        /// @return Constrained size, giving the minimum precedence when bounds conflict.
        float Clamped(float value, float minimum, float maximum) noexcept
        {
            return std::max(std::min(value, maximum), minimum);
        }

        /// Determines the intrinsic request before arrangement.
        ///
        /// @param length Sizing rule for one axis.
        /// @param content Space requested by the node's content or children.
        /// @return Fixed dimension or measured content for other modes.
        float Wanted(const Length& length, float content) noexcept
        {
            return length.Type == Length::Mode::Fixed ? length.Value : content;
        }

    }

    NodeTree::NodeTree()
    {
        root = Create({}, "root");
    }

    NodeTree::~NodeTree() = default;

    NodeID NodeTree::Create(NodeID parent, std::string_view name)
    {
        std::uint32_t index;
        if (!free.empty())
        {
            index = free.back();
            free.pop_back();
        }
        else
        {
            index = static_cast<std::uint32_t>(nodes.size());
            nodes.emplace_back();
            names.emplace_back();
            layouts.emplace_back();
            transforms.emplace_back();
            contentSizes.emplace_back();
            measured.emplace_back();
            slots.emplace_back();
            worlds.emplace_back();
            opacities.emplace_back();
            colours.emplace_back();
            spaces.emplace_back();
        }
        Record& made = nodes[index];
        made = Record{ .Generation = made.Generation, .Alive = true };
        names[index] = name;
        layouts[index] = {};
        transforms[index] = {};
        contentSizes[index] = {};
        measured[index] = {};
        slots[index] = {};
        worlds[index] = {};
        opacities[index] = 1.f;
        colours[index] = {};
        spaces[index] = {};
        if (parent)
        {
            Link(index, parent.Index, nodes[parent.Index].LastChild);
        }
        MarkLayout(index);
        MarkTransform(index);
        drawingChanged = true;
        return { index, made.Generation };
    }

    void NodeTree::Destroy(NodeID node)
    {
        if (!IsAlive(node) || node.Index == RootIndex)
        {
            return;
        }
        // Its children first, while they are still linked.
        while (nodes[node.Index].FirstChild != NodeID::NoIndex)
        {
            Destroy(IDOf(nodes[node.Index].FirstChild));
        }
        for (std::size_t type = 0; type < storages.size(); type++)
        {
            if (!storages[type])
            {
                continue;
            }
            if (const std::uint32_t index = storages[type]->IndexOf(node.Index); index != ComponentStorage::None)
            {
                RemoveComponent(static_cast<std::uint16_t>(type), node.Index, index);
            }
        }
        Record& gone = nodes[node.Index];
        Unlink(node.Index);
        MarkLayout(gone.Parent);
        gone.Alive = false;
        gone.Generation++;
        names[node.Index].clear();
        free.push_back(node.Index);
        drawingChanged = true;
    }

    bool NodeTree::MoveBefore(NodeID node, NodeID sibling)
    {
        if (!Siblings(node, sibling))
        {
            return false;
        }
        const std::uint32_t parent = nodes[node.Index].Parent;
        Unlink(node.Index);
        Link(node.Index, parent, nodes[sibling.Index].Previous);
        MarkLayout(parent);
        MarkTransform(node.Index);
        drawingChanged = true;
        return true;
    }

    bool NodeTree::MoveAfter(NodeID node, NodeID sibling)
    {
        if (!Siblings(node, sibling))
        {
            return false;
        }
        const std::uint32_t parent = nodes[node.Index].Parent;
        Unlink(node.Index);
        Link(node.Index, parent, sibling.Index);
        MarkLayout(parent);
        MarkTransform(node.Index);
        drawingChanged = true;
        return true;
    }

    bool NodeTree::Siblings(NodeID node, NodeID sibling) const noexcept
    {
        return IsAlive(node) && IsAlive(sibling) && node.Index != sibling.Index && node.Index != RootIndex && nodes[node.Index].Parent == nodes[sibling.Index].Parent;
    }

    void NodeTree::Unlink(std::uint32_t node) noexcept
    {
        Record& gone = nodes[node];
        Record& above = nodes[gone.Parent];
        if (gone.Previous != NodeID::NoIndex)
        {
            nodes[gone.Previous].Next = gone.Next;
        }
        else
        {
            above.FirstChild = gone.Next;
        }
        if (gone.Next != NodeID::NoIndex)
        {
            nodes[gone.Next].Previous = gone.Previous;
        }
        else
        {
            above.LastChild = gone.Previous;
        }
        gone.Previous = NodeID::NoIndex;
        gone.Next = NodeID::NoIndex;
    }

    void NodeTree::Link(std::uint32_t node, std::uint32_t parent, std::uint32_t previous) noexcept
    {
        Record& linked = nodes[node];
        Record& above = nodes[parent];
        linked.Parent = parent;
        linked.Previous = previous;
        linked.Next = previous != NodeID::NoIndex ? nodes[previous].Next : above.FirstChild;
        if (previous != NodeID::NoIndex)
        {
            nodes[previous].Next = node;
        }
        else
        {
            above.FirstChild = node;
        }
        if (linked.Next != NodeID::NoIndex)
        {
            nodes[linked.Next].Previous = node;
        }
        else
        {
            above.LastChild = node;
        }
    }

    NodeID NodeTree::Find(NodeID from, std::string_view path) const noexcept
    {
        NodeID at = from;
        while (at && !path.empty())
        {
            const std::size_t slash = path.find('/');
            const std::string_view step = path.substr(0, slash);
            path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
            NodeID child = FirstChild(at);
            while (child && names[child.Index] != step)
            {
                child = NextSibling(child);
            }
            at = child;
        }
        return at;
    }

    void NodeTree::SetContentSize(NodeID node, Point size) noexcept
    {
        if (contentSizes[node.Index] != size)
        {
            contentSizes[node.Index] = size;
            MarkLayout(node.Index);
        }
    }

    void NodeTree::Place(NodeID child, const Rect& slot) noexcept
    {
        Rect& current = slots[child.Index];
        if (current == slot)
        {
            return;
        }
        const bool resized = current.Width != slot.Width || current.Height != slot.Height;
        current = slot;
        MarkTransform(child.Index);
        if (resized)
        {
            // Its children are placed again in its new size; nothing above it changes.
            nodes[child.Index].LayoutChanged = true;
        }
    }

    void NodeTree::Overlay(NodeID node, const Rect& content) noexcept
    {
        for (std::uint32_t child = nodes[node.Index].FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
        {
            OverlayChild(child, content);
        }
    }

    void NodeTree::OverlayAbsolute(NodeID node, const Rect& content) noexcept
    {
        for (std::uint32_t child = nodes[node.Index].FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
        {
            if (layouts[child].Absolute)
            {
                OverlayChild(child, content);
            }
        }
    }

    void NodeTree::OverlayChild(std::uint32_t child, const Rect& content) noexcept
    {
        const Layout& layout = layouts[child];
        const Point available = { std::max(content.Width - layout.Margin.Left - layout.Margin.Right, 0.f), std::max(content.Height - layout.Margin.Top - layout.Margin.Bottom, 0.f) };
        const Point natural = measured[child];
        const Point size = { std::max(Clamped(layout.Width.Resolve(natural.X, available.X, content.Width), layout.Minimum.X, layout.Maximum.X), 0.f), std::max(Clamped(layout.Height.Resolve(natural.Y, available.Y, content.Height), layout.Minimum.Y, layout.Maximum.Y), 0.f) };
        Place(IDOf(child), { content.X + layout.Margin.Left + layout.Align.X * (available.X - size.X), content.Y + layout.Margin.Top + layout.Align.Y * (available.Y - size.Y), size.X, size.Y });
    }

    void NodeTree::SetContentSpace(NodeID node, const ContentSpace& space) noexcept
    {
        if (spaces[node.Index] != space)
        {
            spaces[node.Index] = space;
            MarkTransform(node.Index);
        }
    }

    float NodeTree::UnitPixels(NodeID node) const noexcept
    {
        float pixels = surface.PixelsPerUnit;
        for (std::uint32_t at = nodes[node.Index].Parent; at != NodeID::NoIndex; at = nodes[at].Parent)
        {
            pixels *= spaces[at].Scale;
        }
        return pixels;
    }

    bool NodeTree::Update(const Surface& latest)
    {
        if (latest.Size != surface.Size)
        {
            MarkLayout(RootIndex);
        }
        const bool scaled = latest.PixelsPerUnit != surface.PixelsPerUnit || latest.UIScale != surface.UIScale;
        const bool remeasured = latest.Text != surface.Text;
        if (scaled || remeasured)
        {
            // Those that size their space by them, as canvas scalers do, and those that
            // measure their text.
            for (const std::unique_ptr<ComponentStorage>& storage : storages)
            {
                if (storage && ((scaled && storage->FollowsSurface()) || (remeasured && storage->Sizes())))
                {
                    for (std::uint32_t index = 0; index < storage->GetSize(); index++)
                    {
                        MarkLayout(storage->OwnerAt(index));
                    }
                }
            }
        }
        surface = latest;
        if (nodes[RootIndex].LayoutChanged)
        {
            Measure(RootIndex);
            Place(root, { 0.f, 0.f, latest.Size.X, latest.Size.Y });
            Arrange(RootIndex);
        }
        if (nodes[RootIndex].TransformChanged)
        {
            TransformTree(RootIndex, {}, 1.f, {}, true, false);
        }
        return drawingChanged;
    }

    void NodeTree::Draw(Painter& painter)
    {
        DrawTree(RootIndex, painter);
        painter.SetTransform({});
        painter.SetOpacity(1.f);
        painter.SetColourTransform({});
        drawingChanged = false;
    }

    void NodeTree::RemoveComponent(std::uint16_t type, std::uint32_t node, std::uint32_t index) noexcept
    {
        Record& owner = nodes[node];
        if (owner.Drawer == type)
        {
            owner.Drawer = NoType;
            if (storages[type]->Sizes())
            {
                MarkLayout(node);
            }
        }
        if (owner.Arranger == type)
        {
            owner.Arranger = NoType;
            MarkLayout(node);
        }
        storages[type]->RemoveAt(index);
        drawingChanged = true;
    }

    void NodeTree::DropStorage(std::uint16_t type) noexcept
    {
        ComponentStorage& storage = *storages[type];
        while (storage.GetSize() != 0)
        {
            const auto last = static_cast<std::uint32_t>(storage.GetSize() - 1);
            RemoveComponent(type, storage.OwnerAt(last), last);
        }
        storages[type].reset();
    }

    void NodeTree::MarkLayout(std::uint32_t node) noexcept
    {
        // Up to where it is already marked, as everything above that is.
        for (std::uint32_t at = node; at != NodeID::NoIndex && !nodes[at].LayoutChanged; at = nodes[at].Parent)
        {
            nodes[at].LayoutChanged = true;
        }
    }

    void NodeTree::MarkTransform(std::uint32_t node) noexcept
    {
        nodes[node].OwnTransformChanged = true;
        for (std::uint32_t at = node; at != NodeID::NoIndex && !nodes[at].TransformChanged; at = nodes[at].Parent)
        {
            nodes[at].TransformChanged = true;
        }
    }

    Point NodeTree::Measure(std::uint32_t node)
    {
        const Record& measuring = nodes[node];
        if (!measuring.LayoutChanged)
        {
            return measured[node];
        }
        Point content;
        for (std::uint32_t child = measuring.FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
        {
            const Point wants = Measure(child) + layouts[child].Margin.GetTotal();
            // Measured for its own slot, not its parent's.
            if (!layouts[child].Absolute)
            {
                content = { std::max(content.X, wants.X), std::max(content.Y, wants.Y) };
            }
        }
        // In its own units.
        content = content * spaces[node].Scale;
        if (measuring.Arranger != NoType)
        {
            const ComponentStorage& arranger = *storages[measuring.Arranger];
            content = arranger.MeasureAt(arranger.IndexOf(node), *this, IDOf(node));
        }
        // Its own content, its text or image, which its children may outgrow.
        Point own = contentSizes[node];
        if (measuring.Drawer != NoType && storages[measuring.Drawer]->Sizes())
        {
            const ComponentStorage& drawer = *storages[measuring.Drawer];
            own = drawer.ContentSizeAt(drawer.IndexOf(node), *this);
        }
        content = { std::max(content.X, own.X), std::max(content.Y, own.Y) };
        const Layout& layout = layouts[node];
        content = content + layout.Padding.GetTotal();
        const Point wants = { Clamped(Wanted(layout.Width, content.X), layout.Minimum.X, layout.Maximum.X), Clamped(Wanted(layout.Height, content.Y), layout.Minimum.Y, layout.Maximum.Y) };
        measured[node] = wants;
        return wants;
    }

    void NodeTree::Arrange(std::uint32_t node)
    {
        Record& arranging = nodes[node];
        arranging.LayoutChanged = false;
        const Rect& slot = slots[node];
        const Edges& padding = layouts[node].Padding;
        const Rect content = { padding.Left, padding.Top, std::max(slot.Width - padding.Left - padding.Right, 0.f), std::max(slot.Height - padding.Top - padding.Bottom, 0.f) };
        if (arranging.Arranger != NoType)
        {
            const ComponentStorage& arranger = *storages[arranging.Arranger];
            arranger.ArrangeAt(arranger.IndexOf(node), *this, IDOf(node), content);
        }
        else
        {
            // In its children's units.
            const ContentSpace& space = spaces[node];
            Overlay(IDOf(node), { (content.X - space.Offset.X) / space.Scale, (content.Y - space.Offset.Y) / space.Scale, content.Width / space.Scale, content.Height / space.Scale });
        }
        // Those whose size or layout changed place their own children again.
        for (std::uint32_t child = nodes[node].FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
        {
            if (nodes[child].LayoutChanged)
            {
                Arrange(child);
            }
        }
    }

    void NodeTree::TransformTree(std::uint32_t node, const Affine& parent, float opacity, const ColourTransform& colour, bool shown, bool changed)
    {
        Record& transforming = nodes[node];
        changed = changed || transforming.OwnTransformChanged;
        if (changed)
        {
            const Rect& slot = slots[node];
            const Transform& transform = transforms[node];
            const Point pivot = slot.GetSize().Scaled(transform.Pivot);
            const Affine local = Affine::Translation(slot.GetOrigin() + transform.Translation + pivot) * Affine::Rotation(transform.Rotation) * Affine::Scaling(transform.Scale) * Affine::Translation({ -pivot.X, -pivot.Y });
            worlds[node] = parent * local;
            opacities[node] = opacity * transform.Opacity;
            colours[node] = transform.Colour.Then(colour);
            transforming.Shown = shown && transform.Visible;
            drawingChanged = true;
        }
        if (changed || transforming.TransformChanged)
        {
            const ContentSpace& space = spaces[node];
            const Affine inner = space == ContentSpace{} ? worlds[node] : worlds[node] * Affine::Translation(space.Offset) * Affine::Scaling({ space.Scale, space.Scale });
            for (std::uint32_t child = transforming.FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
            {
                TransformTree(child, inner, opacities[node], colours[node], transforming.Shown, changed);
            }
        }
        transforming.TransformChanged = false;
        transforming.OwnTransformChanged = false;
    }

    void NodeTree::DrawTree(std::uint32_t node, Painter& painter) const
    {
        const Record& drawing = nodes[node];
        if (!drawing.Shown || opacities[node] <= 0.f)
        {
            return;
        }
        const std::optional<Rect>& clip = transforms[node].Clip;
        if (clip)
        {
            if (clip->Width <= 0.f || clip->Height <= 0.f)
            {
                return;
            }
            painter.SetTransform(worlds[node]);
            painter.PushClip(*clip);
        }
        if (drawing.Drawer != NoType)
        {
            const ComponentStorage& drawer = *storages[drawing.Drawer];
            painter.SetTransform(worlds[node]);
            painter.SetOpacity(opacities[node]);
            painter.SetColourTransform(colours[node]);
            drawer.DrawAt(drawer.IndexOf(node), painter, slots[node].GetSize());
        }
        const bool layered = [&]
        {
            for (std::uint32_t child = drawing.FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
            {
                if (transforms[child].Layer != 0)
                {
                    return true;
                }
            }
            return false;
        }();
        if (!layered)
        {
            for (std::uint32_t child = drawing.FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
            {
                DrawTree(child, painter);
            }
        }
        else
        {
            // Its children by layer, in the tree's order within one, after those of the
            // nodes being drawn above it; theirs follow, and are gone again as they end.
            const std::size_t start = drawOrder.size();
            for (std::uint32_t child = drawing.FirstChild; child != NodeID::NoIndex; child = nodes[child].Next)
            {
                drawOrder.push_back(child);
            }
            const std::size_t end = drawOrder.size();
            std::stable_sort(drawOrder.begin() + static_cast<std::ptrdiff_t>(start), drawOrder.end(), [this](std::uint32_t left, std::uint32_t right)
            {
                return transforms[left].Layer < transforms[right].Layer;
            });
            for (std::size_t at = start; at < end; at++)
            {
                DrawTree(drawOrder[at], painter);
            }
            drawOrder.resize(start);
        }
        if (clip)
        {
            painter.PopClip();
        }
    }
}
