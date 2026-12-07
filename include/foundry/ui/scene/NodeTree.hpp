#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Node.hpp>

#include <concepts>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace foundry::ui::scene
{
    class NodeTree;
    class Painter;

    // A component that draws its node, in the node's own space, from (0, 0) to its slot's
    // size. A node has one at most.
    template <typename T>
    concept DrawingComponent = requires(const T& component, Painter& painter, Point size) {
        { component.draw(painter, size) } -> std::same_as<void>;
    };

    // A drawing component that also says what its node's content measures, as text or an
    // image does, in place of NodeTree::setContentSize: its node is laid out again as it is
    // edited, and as the surface's text measure changes.
    template <typename T>
    concept SizingComponent = DrawingComponent<T> && requires(const T& component, const NodeTree& tree) {
        { component.contentSize(tree) } -> std::same_as<Point>;
    };

    // A component that lays its node's children out in place of the default, which places
    // each in the node's content box by its own layout. A node has one at most.
    //
    // measure gives the size its children want together, without the node's padding; arrange
    // gives each child its slot (NodeTree::place) within content, the node's slot inside its
    // padding, in the node's units.
    template <typename T>
    concept ArrangingComponent = requires(const T& component, const NodeTree& tree, NodeTree& editable, NodeID node, Rect content) {
        { component.measure(tree, node) } -> std::same_as<Point>;
        { component.arrange(editable, node, content) } -> std::same_as<void>;
    };

    // A component whose arranging depends on the surface's pixels or UI SCALE, not only on
    // its node's slot, which it declares with a FollowsSurface true: its node is laid out
    // again when they change. Where the surface's size alone changes, the root is.
    template <typename T>
    concept SurfaceComponent = ArrangingComponent<T> && requires {
        requires T::FollowsSurface;
    };

    // The components of one type in a tree, dense, each with the index of its node.
    class ComponentStorage
    {
    public:
        static constexpr std::uint32_t None = NodeID::NoIndex;

        virtual ~ComponentStorage() = default;

        // The component's index for a node's, or None.
        std::uint32_t indexOf(std::uint32_t node) const noexcept
        {
            return node < m_Sparse.size() ? m_Sparse[node] : None;
        }

        std::uint32_t ownerAt(std::uint32_t index) const noexcept
        {
            return m_Owners[index];
        }

        std::size_t size() const noexcept
        {
            return m_Owners.size();
        }

        bool followsSurface() const noexcept
        {
            return m_FollowsSurface;
        }

        bool sizes() const noexcept
        {
            return m_Sizes;
        }

    protected:
        ComponentStorage(bool followsSurface, bool sizes) noexcept :
            m_FollowsSurface(followsSurface),
            m_Sizes(sizes)
        {
        }

        friend class NodeTree;

        virtual void removeAt(std::uint32_t index) noexcept = 0;

        virtual void drawAt(std::uint32_t, Painter&, Point) const
        {
        }

        virtual Point measureAt(std::uint32_t, const NodeTree&, NodeID) const
        {
            return {};
        }

        virtual Point contentSizeAt(std::uint32_t, const NodeTree&) const
        {
            return {};
        }

        virtual void arrangeAt(std::uint32_t, NodeTree&, NodeID, Rect) const
        {
        }

        // Records that index now holds node's component.
        void own(std::uint32_t node, std::uint32_t index)
        {
            if (node >= m_Sparse.size())
            {
                m_Sparse.resize(node + 1, None);
            }
            m_Sparse[node] = index;
            if (index == m_Owners.size())
            {
                m_Owners.push_back(node);
            }
            else
            {
                m_Owners[index] = node;
            }
        }

        // Forgets node's, whose index the last one's took, which is dropped.
        void disown(std::uint32_t node, std::uint32_t index) noexcept
        {
            const std::uint32_t last = m_Owners.back();
            m_Owners[index] = last;
            m_Sparse[last] = index;
            m_Owners.pop_back();
            m_Sparse[node] = None;
        }

    private:
        std::vector<std::uint32_t> m_Sparse;
        std::vector<std::uint32_t> m_Owners;
        bool m_FollowsSurface;
        bool m_Sizes;
    };

    template <typename T>
    class ComponentArray final : public ComponentStorage
    {
    public:
        ComponentArray() noexcept :
            ComponentStorage(SurfaceComponent<T>, SizingComponent<T>)
        {
        }

        std::span<T> all() noexcept
        {
            return m_Dense;
        }

        std::span<const T> all() const noexcept
        {
            return m_Dense;
        }

        T* find(std::uint32_t node) noexcept
        {
            const std::uint32_t index = indexOf(node);
            return index == None ? nullptr : &m_Dense[index];
        }

        const T* find(std::uint32_t node) const noexcept
        {
            const std::uint32_t index = indexOf(node);
            return index == None ? nullptr : &m_Dense[index];
        }

    private:
        friend class NodeTree;

        template <typename... Arguments>
        T& emplace(std::uint32_t node, Arguments&&... arguments)
        {
            const auto index = static_cast<std::uint32_t>(m_Dense.size());
            T& made = m_Dense.emplace_back(std::forward<Arguments>(arguments)...);
            own(node, index);
            return made;
        }

        void removeAt(std::uint32_t index) noexcept override
        {
            const std::uint32_t node = ownerAt(index);
            if (index + 1 != m_Dense.size())
            {
                m_Dense[index] = std::move(m_Dense.back());
            }
            m_Dense.pop_back();
            disown(node, index);
        }

        void drawAt(std::uint32_t index, Painter& painter, Point size) const override
        {
            if constexpr (DrawingComponent<T>)
            {
                m_Dense[index].draw(painter, size);
            }
        }

        Point contentSizeAt(std::uint32_t index, const NodeTree& tree) const override
        {
            if constexpr (SizingComponent<T>)
            {
                return m_Dense[index].contentSize(tree);
            }
            return {};
        }

        Point measureAt(std::uint32_t index, const NodeTree& tree, NodeID node) const override
        {
            if constexpr (ArrangingComponent<T>)
            {
                return m_Dense[index].measure(tree, node);
            }
            return {};
        }

        void arrangeAt(std::uint32_t index, NodeTree& tree, NodeID node, Rect content) const override
        {
            if constexpr (ArrangingComponent<T>)
            {
                m_Dense[index].arrange(tree, node, content);
            }
        }

        std::vector<T> m_Dense;
    };

    // A scene's nodes: a tree under one root, kept in flat arrays and referred to by NodeID,
    // with each type of component, plain data, in a dense array of its own.
    //
    // Each frame, update lays out what changed and transforms it: a node's slot comes from
    // its layout and its parent's (measured bottom up, arranged top down, as far as sizes
    // change), and its transform to the canvas from its slot and its Transform. Neither runs
    // where nothing changed. draw records the tree, from the root down and each node before
    // its children, through each node's drawing component. Editing anything a node is drawn
    // with marks the drawing changed, so that a scene records it again only then.
    //
    // Not thread-safe: a scene's tree is used on the title's thread.
    class FOUNDRY_API NodeTree
    {
    public:
        NodeTree();
        ~NodeTree();
        NodeTree(const NodeTree&) = delete;
        NodeTree& operator=(const NodeTree&) = delete;

        // Covers the canvas; it is never destroyed.
        NodeID root() const noexcept
        {
            return m_Root;
        }

        // A new last child of parent's, filling it, until its layout says otherwise.
        NodeID create(NodeID parent, std::string_view name = {});
        // Destroys node, its children and their components. Not the root.
        void destroy(NodeID node);
        // Moves node to just before or after sibling, a child of the same parent, among its
        // siblings: where it is laid out and drawn. False, and nothing moved, where they are
        // not siblings.
        bool moveBefore(NodeID node, NodeID sibling);
        bool moveAfter(NodeID node, NodeID sibling);

        bool alive(NodeID node) const noexcept
        {
            return node.Index < m_Nodes.size() && m_Nodes[node.Index].Generation == node.Generation && m_Nodes[node.Index].Alive;
        }

        // The node at index, as a component array's ownerAt gives it.
        NodeID nodeAt(std::uint32_t index) const noexcept
        {
            return idOf(index);
        }

        NodeID parent(NodeID node) const noexcept
        {
            return idOf(record(node).Parent);
        }

        NodeID firstChild(NodeID node) const noexcept
        {
            return idOf(record(node).FirstChild);
        }

        NodeID nextSibling(NodeID node) const noexcept
        {
            return idOf(record(node).Next);
        }

        const std::string& name(NodeID node) const noexcept
        {
            return m_Names[node.Index];
        }

        // A descendant of from by its names, as "panel/list/resume", or none.
        NodeID find(NodeID from, std::string_view path) const noexcept;

        const Layout& layout(NodeID node) const noexcept
        {
            return m_Layouts[node.Index];
        }

        // Lays the tree out again from node up.
        Layout& editLayout(NodeID node) noexcept
        {
            markLayout(node.Index);
            return m_Layouts[node.Index];
        }

        const Transform& transform(NodeID node) const noexcept
        {
            return m_Transforms[node.Index];
        }

        // Transforms node and its children again; lays nothing out.
        Transform& editTransform(NodeID node) noexcept
        {
            markTransform(node.Index);
            return m_Transforms[node.Index];
        }

        // What a node measures where its layout fits its content, without a component that
        // sizes it, its children's aside.
        void setContentSize(NodeID node, Point size) noexcept;

        // As last laid out: its slot in its parent's units, from the parent slot's origin.
        const Rect& slot(NodeID node) const noexcept
        {
            return m_Slots[node.Index];
        }

        // Gives child its slot: for an arranging component's arrange.
        void place(NodeID child, const Rect& slot) noexcept;

        // Places node's children as a node without an arranging component does, each by its
        // own layout within content, in their units: for an arranging component's arrange.
        void overlay(NodeID node, const Rect& content) noexcept;
        // Places node's absolute children (Layout::Absolute) so: for an arranging component
        // that lays the others out, in its arrange.
        void overlayAbsolute(NodeID node, const Rect& content) noexcept;

        // The units node's children are in: for a component that starts a space of its own,
        // in its arrange. Transforms node's children again where it changes.
        const ContentSpace& contentSpace(NodeID node) const noexcept
        {
            return m_Spaces[node.Index];
        }

        void setContentSpace(NodeID node, const ContentSpace& space) noexcept;

        // How many of the display's pixels one of node's own units is, as laid out: the
        // surface's, through the content spaces above node. Transforms leave it as it is.
        float unitPixels(NodeID node) const noexcept;

        // As last updated.
        const Surface& surface() const noexcept
        {
            return m_Surface;
        }

        // What node measured, its margin left out: for an arranging component's measure.
        Point measured(NodeID node) const noexcept
        {
            return m_Measured[node.Index];
        }

        // As last transformed: its transform to the canvas, its opacity and colour transform,
        // and whether it is drawn.
        const Affine& world(NodeID node) const noexcept
        {
            return m_Worlds[node.Index];
        }

        float opacity(NodeID node) const noexcept
        {
            return m_Opacities[node.Index];
        }

        const ColourTransform& colourTransform(NodeID node) const noexcept
        {
            return m_Colours[node.Index];
        }

        bool shown(NodeID node) const noexcept
        {
            return m_Nodes[node.Index].Shown;
        }

        // Attaches a T to node. One drawing component and one arranging component a node at
        // most.
        template <typename T, typename... Arguments>
        T& add(NodeID node, Arguments&&... arguments)
        {
            ComponentArray<T>& array = components<T>();
            if (array.find(node.Index))
            {
                throw std::logic_error("ui: node already has the component");
            }
            const std::uint16_t type = m_TypeOf.at(std::type_index(typeid(T)));
            Record& made = m_Nodes[node.Index];
            if constexpr (DrawingComponent<T>)
            {
                if (made.Drawer != NoType)
                {
                    throw std::logic_error("ui: node already has a drawing component");
                }
                made.Drawer = type;
                m_DrawingChanged = true;
                if constexpr (SizingComponent<T>)
                {
                    markLayout(node.Index);
                }
            }
            if constexpr (ArrangingComponent<T>)
            {
                if (made.Arranger != NoType)
                {
                    throw std::logic_error("ui: node already has an arranging component");
                }
                made.Arranger = type;
                markLayout(node.Index);
            }
            return array.emplace(node.Index, std::forward<Arguments>(arguments)...);
        }

        template <typename T>
        const T* get(NodeID node) const noexcept
        {
            const ComponentArray<T>* array = find<T>();
            return array ? array->find(node.Index) : nullptr;
        }

        // node's T to change: draws the tree again, and lays it out again where T arranges or
        // sizes its node.
        template <typename T>
        T* edit(NodeID node) noexcept
        {
            ComponentArray<T>* array = find<T>();
            T* const found = array ? array->find(node.Index) : nullptr;
            if (found)
            {
                m_DrawingChanged = true;
                if constexpr (ArrangingComponent<T> || SizingComponent<T>)
                {
                    markLayout(node.Index);
                }
            }
            return found;
        }

        template <typename T>
        void remove(NodeID node) noexcept
        {
            if (ComponentArray<T>* array = find<T>())
            {
                if (const std::uint32_t index = array->indexOf(node.Index); index != ComponentStorage::None)
                {
                    removeComponent(m_TypeOf.at(std::type_index(typeid(T))), node.Index, index);
                }
            }
        }

        // Removes every T and forgets the type. A mod whose library unloads, as a reloadable
        // one does, calls it in its Stop for each component type of its own on a tree that
        // outlives it, as its code and the type's name go with the library.
        template <typename T>
        void removeAll() noexcept
        {
            if (const auto found = m_TypeOf.find(std::type_index(typeid(T))); found != m_TypeOf.end())
            {
                const std::uint16_t type = found->second;
                m_TypeOf.erase(found);
                dropStorage(type);
            }
        }

        // All of the tree's T, made where it has none yet, to go through in a pass.
        template <typename T>
        ComponentArray<T>& components()
        {
            const auto [found, inserted] = m_TypeOf.try_emplace(std::type_index(typeid(T)), static_cast<std::uint16_t>(m_Storages.size()));
            if (inserted)
            {
                m_Storages.push_back(std::make_unique<ComponentArray<T>>());
            }
            return static_cast<ComponentArray<T>&>(*m_Storages[found->second]);
        }

        // All of the tree's T, or null where it has none.
        template <typename T>
        const ComponentArray<T>* components() const noexcept
        {
            return find<T>();
        }

        // Lays out and transforms what changed, the root covering the surface. True where the
        // drawing changed since it was last drawn.
        bool update(const Surface& surface);
        // Records the tree's drawing through painter, as last updated.
        void draw(Painter& painter);

    private:
        static constexpr std::uint16_t NoType = 0xFFFF;

        struct Record
        {
            std::uint32_t Generation = 0;
            std::uint32_t Parent = NodeID::NoIndex;
            std::uint32_t FirstChild = NodeID::NoIndex;
            std::uint32_t LastChild = NodeID::NoIndex;
            std::uint32_t Previous = NodeID::NoIndex;
            std::uint32_t Next = NodeID::NoIndex;
            std::uint16_t Drawer = NoType;
            std::uint16_t Arranger = NoType;
            bool Alive = false;
            bool Shown = true;
            // Its layout changed, or one of its descendants'.
            bool LayoutChanged = false;
            // Its slot or transform changed, or one of its descendants'.
            bool TransformChanged = false;
            bool OwnTransformChanged = false;
        };

        const Record& record(NodeID node) const noexcept
        {
            return m_Nodes[node.Index];
        }

        NodeID idOf(std::uint32_t index) const noexcept
        {
            return index == NodeID::NoIndex ? NodeID{} : NodeID{ index, m_Nodes[index].Generation };
        }

        template <typename T>
        ComponentArray<T>* find() const noexcept
        {
            const auto found = m_TypeOf.find(std::type_index(typeid(T)));
            return found == m_TypeOf.end() ? nullptr : static_cast<ComponentArray<T>*>(m_Storages[found->second].get());
        }

        // Takes node out of its parent's children, and puts it back after previous, or first
        // where none.
        void unlink(std::uint32_t node) noexcept;
        void link(std::uint32_t node, std::uint32_t parent, std::uint32_t previous) noexcept;
        bool siblings(NodeID node, NodeID sibling) const noexcept;
        void removeComponent(std::uint16_t type, std::uint32_t node, std::uint32_t index) noexcept;
        // Removes the type's components and its storage, whose slot stays empty.
        void dropStorage(std::uint16_t type) noexcept;
        void markLayout(std::uint32_t node) noexcept;
        // Places child by its own layout within content, as overlay does.
        void overlayChild(std::uint32_t child, const Rect& content) noexcept;
        void markTransform(std::uint32_t node) noexcept;
        Point measure(std::uint32_t node);
        void arrange(std::uint32_t node);
        void transformTree(std::uint32_t node, const Affine& parent, float opacity, const ColourTransform& colour, bool shown, bool changed);
        void drawTree(std::uint32_t node, Painter& painter) const;

        std::vector<Record> m_Nodes;
        std::vector<std::string> m_Names;
        std::vector<Layout> m_Layouts;
        std::vector<Transform> m_Transforms;
        std::vector<Point> m_ContentSizes;
        std::vector<Point> m_Measured;
        std::vector<Rect> m_Slots;
        std::vector<Affine> m_Worlds;
        std::vector<float> m_Opacities;
        std::vector<ColourTransform> m_Colours;
        std::vector<ContentSpace> m_Spaces;
        std::vector<std::uint32_t> m_Free;
        // The children of the nodes being drawn whose children are layered, in the order
        // they are drawn: reused from draw to draw.
        mutable std::vector<std::uint32_t> m_DrawOrder;
        std::vector<std::unique_ptr<ComponentStorage>> m_Storages;
        std::unordered_map<std::type_index, std::uint16_t> m_TypeOf;
        NodeID m_Root;
        Surface m_Surface = { .Size = { -1.f, -1.f } };
        bool m_DrawingChanged = true;
    };
}
