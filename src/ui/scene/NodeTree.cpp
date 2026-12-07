#include <foundry/ui/scene/NodeTree.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>

namespace foundry::ui::scene
{
    namespace
    {
        constexpr std::uint32_t RootIndex = 0;

        float clamped(float value, float minimum, float maximum) noexcept
        {
            return std::max(std::min(value, maximum), minimum);
        }

        // What a node of length on an axis wants, content being its children's or its own.
        float wanted(const Length& length, float content) noexcept
        {
            return length.Type == Length::Mode::Fixed ? length.Value : content;
        }

    }

    NodeTree::NodeTree()
    {
        m_Root = create({}, "root");
    }

    NodeTree::~NodeTree() = default;

    NodeID NodeTree::create(NodeID parent, std::string_view name)
    {
        std::uint32_t index;
        if (!m_Free.empty())
        {
            index = m_Free.back();
            m_Free.pop_back();
        }
        else
        {
            index = static_cast<std::uint32_t>(m_Nodes.size());
            m_Nodes.emplace_back();
            m_Names.emplace_back();
            m_Layouts.emplace_back();
            m_Transforms.emplace_back();
            m_ContentSizes.emplace_back();
            m_Measured.emplace_back();
            m_Slots.emplace_back();
            m_Worlds.emplace_back();
            m_Opacities.emplace_back();
            m_Colours.emplace_back();
            m_Spaces.emplace_back();
        }
        Record& made = m_Nodes[index];
        made = Record{ .Generation = made.Generation, .Alive = true };
        m_Names[index] = name;
        m_Layouts[index] = {};
        m_Transforms[index] = {};
        m_ContentSizes[index] = {};
        m_Measured[index] = {};
        m_Slots[index] = {};
        m_Worlds[index] = {};
        m_Opacities[index] = 1.f;
        m_Colours[index] = {};
        m_Spaces[index] = {};
        if (parent)
        {
            link(index, parent.Index, m_Nodes[parent.Index].LastChild);
        }
        markLayout(index);
        markTransform(index);
        m_DrawingChanged = true;
        return { index, made.Generation };
    }

    void NodeTree::destroy(NodeID node)
    {
        if (!alive(node) || node.Index == RootIndex)
        {
            return;
        }
        // Its children first, while they are still linked.
        while (m_Nodes[node.Index].FirstChild != NodeID::NoIndex)
        {
            destroy(idOf(m_Nodes[node.Index].FirstChild));
        }
        for (std::size_t type = 0; type < m_Storages.size(); type++)
        {
            if (!m_Storages[type])
            {
                continue;
            }
            if (const std::uint32_t index = m_Storages[type]->indexOf(node.Index); index != ComponentStorage::None)
            {
                removeComponent(static_cast<std::uint16_t>(type), node.Index, index);
            }
        }
        Record& gone = m_Nodes[node.Index];
        unlink(node.Index);
        markLayout(gone.Parent);
        gone.Alive = false;
        gone.Generation++;
        m_Names[node.Index].clear();
        m_Free.push_back(node.Index);
        m_DrawingChanged = true;
    }

    bool NodeTree::moveBefore(NodeID node, NodeID sibling)
    {
        if (!siblings(node, sibling))
        {
            return false;
        }
        const std::uint32_t parent = m_Nodes[node.Index].Parent;
        unlink(node.Index);
        link(node.Index, parent, m_Nodes[sibling.Index].Previous);
        markLayout(parent);
        markTransform(node.Index);
        m_DrawingChanged = true;
        return true;
    }

    bool NodeTree::moveAfter(NodeID node, NodeID sibling)
    {
        if (!siblings(node, sibling))
        {
            return false;
        }
        const std::uint32_t parent = m_Nodes[node.Index].Parent;
        unlink(node.Index);
        link(node.Index, parent, sibling.Index);
        markLayout(parent);
        markTransform(node.Index);
        m_DrawingChanged = true;
        return true;
    }

    bool NodeTree::siblings(NodeID node, NodeID sibling) const noexcept
    {
        return alive(node) && alive(sibling) && node.Index != sibling.Index && node.Index != RootIndex && m_Nodes[node.Index].Parent == m_Nodes[sibling.Index].Parent;
    }

    void NodeTree::unlink(std::uint32_t node) noexcept
    {
        Record& gone = m_Nodes[node];
        Record& above = m_Nodes[gone.Parent];
        if (gone.Previous != NodeID::NoIndex)
        {
            m_Nodes[gone.Previous].Next = gone.Next;
        }
        else
        {
            above.FirstChild = gone.Next;
        }
        if (gone.Next != NodeID::NoIndex)
        {
            m_Nodes[gone.Next].Previous = gone.Previous;
        }
        else
        {
            above.LastChild = gone.Previous;
        }
        gone.Previous = NodeID::NoIndex;
        gone.Next = NodeID::NoIndex;
    }

    void NodeTree::link(std::uint32_t node, std::uint32_t parent, std::uint32_t previous) noexcept
    {
        Record& linked = m_Nodes[node];
        Record& above = m_Nodes[parent];
        linked.Parent = parent;
        linked.Previous = previous;
        linked.Next = previous != NodeID::NoIndex ? m_Nodes[previous].Next : above.FirstChild;
        if (previous != NodeID::NoIndex)
        {
            m_Nodes[previous].Next = node;
        }
        else
        {
            above.FirstChild = node;
        }
        if (linked.Next != NodeID::NoIndex)
        {
            m_Nodes[linked.Next].Previous = node;
        }
        else
        {
            above.LastChild = node;
        }
    }

    NodeID NodeTree::find(NodeID from, std::string_view path) const noexcept
    {
        NodeID at = from;
        while (at && !path.empty())
        {
            const std::size_t slash = path.find('/');
            const std::string_view step = path.substr(0, slash);
            path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
            NodeID child = firstChild(at);
            while (child && m_Names[child.Index] != step)
            {
                child = nextSibling(child);
            }
            at = child;
        }
        return at;
    }

    void NodeTree::setContentSize(NodeID node, Point size) noexcept
    {
        if (m_ContentSizes[node.Index] != size)
        {
            m_ContentSizes[node.Index] = size;
            markLayout(node.Index);
        }
    }

    void NodeTree::place(NodeID child, const Rect& slot) noexcept
    {
        Rect& current = m_Slots[child.Index];
        if (current == slot)
        {
            return;
        }
        const bool resized = current.Width != slot.Width || current.Height != slot.Height;
        current = slot;
        markTransform(child.Index);
        if (resized)
        {
            // Its children are placed again in its new size; nothing above it changes.
            m_Nodes[child.Index].LayoutChanged = true;
        }
    }

    void NodeTree::overlay(NodeID node, const Rect& content) noexcept
    {
        for (std::uint32_t child = m_Nodes[node.Index].FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
        {
            overlayChild(child, content);
        }
    }

    void NodeTree::overlayAbsolute(NodeID node, const Rect& content) noexcept
    {
        for (std::uint32_t child = m_Nodes[node.Index].FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
        {
            if (m_Layouts[child].Absolute)
            {
                overlayChild(child, content);
            }
        }
    }

    void NodeTree::overlayChild(std::uint32_t child, const Rect& content) noexcept
    {
        const Layout& layout = m_Layouts[child];
        const Point available = { std::max(content.Width - layout.Margin.Left - layout.Margin.Right, 0.f), std::max(content.Height - layout.Margin.Top - layout.Margin.Bottom, 0.f) };
        const Point measured = m_Measured[child];
        const Point size = { std::max(clamped(layout.Width.resolve(measured.X, available.X, content.Width), layout.Minimum.X, layout.Maximum.X), 0.f), std::max(clamped(layout.Height.resolve(measured.Y, available.Y, content.Height), layout.Minimum.Y, layout.Maximum.Y), 0.f) };
        place(idOf(child), { content.X + layout.Margin.Left + layout.Align.X * (available.X - size.X), content.Y + layout.Margin.Top + layout.Align.Y * (available.Y - size.Y), size.X, size.Y });
    }

    void NodeTree::setContentSpace(NodeID node, const ContentSpace& space) noexcept
    {
        if (m_Spaces[node.Index] != space)
        {
            m_Spaces[node.Index] = space;
            markTransform(node.Index);
        }
    }

    float NodeTree::unitPixels(NodeID node) const noexcept
    {
        float pixels = m_Surface.PixelsPerUnit;
        for (std::uint32_t at = m_Nodes[node.Index].Parent; at != NodeID::NoIndex; at = m_Nodes[at].Parent)
        {
            pixels *= m_Spaces[at].Scale;
        }
        return pixels;
    }

    bool NodeTree::update(const Surface& surface)
    {
        if (surface.Size != m_Surface.Size)
        {
            markLayout(RootIndex);
        }
        const bool scaled = surface.PixelsPerUnit != m_Surface.PixelsPerUnit || surface.UIScale != m_Surface.UIScale;
        const bool measured = surface.Text != m_Surface.Text;
        if (scaled || measured)
        {
            // Those that size their space by them, as canvas scalers do, and those that
            // measure their text.
            for (const std::unique_ptr<ComponentStorage>& storage : m_Storages)
            {
                if (storage && ((scaled && storage->followsSurface()) || (measured && storage->sizes())))
                {
                    for (std::uint32_t index = 0; index < storage->size(); index++)
                    {
                        markLayout(storage->ownerAt(index));
                    }
                }
            }
        }
        m_Surface = surface;
        if (m_Nodes[RootIndex].LayoutChanged)
        {
            measure(RootIndex);
            place(m_Root, { 0.f, 0.f, surface.Size.X, surface.Size.Y });
            arrange(RootIndex);
        }
        if (m_Nodes[RootIndex].TransformChanged)
        {
            transformTree(RootIndex, {}, 1.f, {}, true, false);
        }
        return m_DrawingChanged;
    }

    void NodeTree::draw(Painter& painter)
    {
        drawTree(RootIndex, painter);
        painter.setTransform({});
        painter.setOpacity(1.f);
        painter.setColourTransform({});
        m_DrawingChanged = false;
    }

    void NodeTree::removeComponent(std::uint16_t type, std::uint32_t node, std::uint32_t index) noexcept
    {
        Record& owner = m_Nodes[node];
        if (owner.Drawer == type)
        {
            owner.Drawer = NoType;
            if (m_Storages[type]->sizes())
            {
                markLayout(node);
            }
        }
        if (owner.Arranger == type)
        {
            owner.Arranger = NoType;
            markLayout(node);
        }
        m_Storages[type]->removeAt(index);
        m_DrawingChanged = true;
    }

    void NodeTree::dropStorage(std::uint16_t type) noexcept
    {
        ComponentStorage& storage = *m_Storages[type];
        while (storage.size() != 0)
        {
            const auto last = static_cast<std::uint32_t>(storage.size() - 1);
            removeComponent(type, storage.ownerAt(last), last);
        }
        m_Storages[type].reset();
    }

    void NodeTree::markLayout(std::uint32_t node) noexcept
    {
        // Up to where it is already marked, as everything above that is.
        for (std::uint32_t at = node; at != NodeID::NoIndex && !m_Nodes[at].LayoutChanged; at = m_Nodes[at].Parent)
        {
            m_Nodes[at].LayoutChanged = true;
        }
    }

    void NodeTree::markTransform(std::uint32_t node) noexcept
    {
        m_Nodes[node].OwnTransformChanged = true;
        for (std::uint32_t at = node; at != NodeID::NoIndex && !m_Nodes[at].TransformChanged; at = m_Nodes[at].Parent)
        {
            m_Nodes[at].TransformChanged = true;
        }
    }

    Point NodeTree::measure(std::uint32_t node)
    {
        const Record& measuring = m_Nodes[node];
        if (!measuring.LayoutChanged)
        {
            return m_Measured[node];
        }
        Point content;
        for (std::uint32_t child = measuring.FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
        {
            const Point wants = measure(child) + m_Layouts[child].Margin.total();
            // Measured for its own slot, not its parent's.
            if (!m_Layouts[child].Absolute)
            {
                content = { std::max(content.X, wants.X), std::max(content.Y, wants.Y) };
            }
        }
        // In its own units.
        content = content * m_Spaces[node].Scale;
        if (measuring.Arranger != NoType)
        {
            const ComponentStorage& arranger = *m_Storages[measuring.Arranger];
            content = arranger.measureAt(arranger.indexOf(node), *this, idOf(node));
        }
        // Its own content, its text or image, which its children may outgrow.
        Point own = m_ContentSizes[node];
        if (measuring.Drawer != NoType && m_Storages[measuring.Drawer]->sizes())
        {
            const ComponentStorage& drawer = *m_Storages[measuring.Drawer];
            own = drawer.contentSizeAt(drawer.indexOf(node), *this);
        }
        content = { std::max(content.X, own.X), std::max(content.Y, own.Y) };
        const Layout& layout = m_Layouts[node];
        content = content + layout.Padding.total();
        const Point wants = { clamped(wanted(layout.Width, content.X), layout.Minimum.X, layout.Maximum.X), clamped(wanted(layout.Height, content.Y), layout.Minimum.Y, layout.Maximum.Y) };
        m_Measured[node] = wants;
        return wants;
    }

    void NodeTree::arrange(std::uint32_t node)
    {
        Record& arranging = m_Nodes[node];
        arranging.LayoutChanged = false;
        const Rect& slot = m_Slots[node];
        const Edges& padding = m_Layouts[node].Padding;
        const Rect content = { padding.Left, padding.Top, std::max(slot.Width - padding.Left - padding.Right, 0.f), std::max(slot.Height - padding.Top - padding.Bottom, 0.f) };
        if (arranging.Arranger != NoType)
        {
            const ComponentStorage& arranger = *m_Storages[arranging.Arranger];
            arranger.arrangeAt(arranger.indexOf(node), *this, idOf(node), content);
        }
        else
        {
            // In its children's units.
            const ContentSpace& space = m_Spaces[node];
            overlay(idOf(node), { (content.X - space.Offset.X) / space.Scale, (content.Y - space.Offset.Y) / space.Scale, content.Width / space.Scale, content.Height / space.Scale });
        }
        // Those whose size or layout changed place their own children again.
        for (std::uint32_t child = m_Nodes[node].FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
        {
            if (m_Nodes[child].LayoutChanged)
            {
                arrange(child);
            }
        }
    }

    void NodeTree::transformTree(std::uint32_t node, const Affine& parent, float opacity, const ColourTransform& colour, bool shown, bool changed)
    {
        Record& transforming = m_Nodes[node];
        changed = changed || transforming.OwnTransformChanged;
        if (changed)
        {
            const Rect& slot = m_Slots[node];
            const Transform& transform = m_Transforms[node];
            const Point pivot = slot.size().scaled(transform.Pivot);
            const Affine local = Affine::translation(slot.origin() + transform.Translation + pivot) * Affine::rotation(transform.Rotation) * Affine::scaling(transform.Scale) * Affine::translation({ -pivot.X, -pivot.Y });
            m_Worlds[node] = parent * local;
            m_Opacities[node] = opacity * transform.Opacity;
            m_Colours[node] = transform.Colour.then(colour);
            transforming.Shown = shown && transform.Visible;
            m_DrawingChanged = true;
        }
        if (changed || transforming.TransformChanged)
        {
            const ContentSpace& space = m_Spaces[node];
            const Affine inner = space == ContentSpace{} ? m_Worlds[node] : m_Worlds[node] * Affine::translation(space.Offset) * Affine::scaling({ space.Scale, space.Scale });
            for (std::uint32_t child = transforming.FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
            {
                transformTree(child, inner, m_Opacities[node], m_Colours[node], transforming.Shown, changed);
            }
        }
        transforming.TransformChanged = false;
        transforming.OwnTransformChanged = false;
    }

    void NodeTree::drawTree(std::uint32_t node, Painter& painter) const
    {
        const Record& drawing = m_Nodes[node];
        if (!drawing.Shown || m_Opacities[node] <= 0.f)
        {
            return;
        }
        const std::optional<Rect>& clip = m_Transforms[node].Clip;
        if (clip)
        {
            if (clip->Width <= 0.f || clip->Height <= 0.f)
            {
                return;
            }
            painter.setTransform(m_Worlds[node]);
            painter.pushClip(*clip);
        }
        if (drawing.Drawer != NoType)
        {
            const ComponentStorage& drawer = *m_Storages[drawing.Drawer];
            painter.setTransform(m_Worlds[node]);
            painter.setOpacity(m_Opacities[node]);
            painter.setColourTransform(m_Colours[node]);
            drawer.drawAt(drawer.indexOf(node), painter, m_Slots[node].size());
        }
        const bool layered = [&]
        {
            for (std::uint32_t child = drawing.FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
            {
                if (m_Transforms[child].Layer != 0)
                {
                    return true;
                }
            }
            return false;
        }();
        if (!layered)
        {
            for (std::uint32_t child = drawing.FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
            {
                drawTree(child, painter);
            }
        }
        else
        {
            // Its children by layer, in the tree's order within one, after those of the
            // nodes being drawn above it; theirs follow, and are gone again as they end.
            const std::size_t start = m_DrawOrder.size();
            for (std::uint32_t child = drawing.FirstChild; child != NodeID::NoIndex; child = m_Nodes[child].Next)
            {
                m_DrawOrder.push_back(child);
            }
            const std::size_t end = m_DrawOrder.size();
            std::stable_sort(m_DrawOrder.begin() + static_cast<std::ptrdiff_t>(start), m_DrawOrder.end(), [this](std::uint32_t left, std::uint32_t right)
            {
                return m_Transforms[left].Layer < m_Transforms[right].Layer;
            });
            for (std::size_t at = start; at < end; at++)
            {
                drawTree(m_DrawOrder[at], painter);
            }
            m_DrawOrder.resize(start);
        }
        if (clip)
        {
            painter.popClip();
        }
    }
}
