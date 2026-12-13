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
        { component.Draw(painter, size) } -> std::same_as<void>;
    };

    // A drawing component that also says what its node's content measures, as text or an
    // image does, in place of NodeTree::SetContentSize: its node is laid out again as it is
    // edited, and as the surface's text measure changes.
    template <typename T>
    concept SizingComponent = DrawingComponent<T> && requires(const T& component, const NodeTree& tree) {
        { component.ContentSize(tree) } -> std::same_as<Point>;
    };

    // A component that lays its node's children out in place of the default, which places
    // each in the node's content box by its own layout. A node has one at most.
    //
    // measure gives the size its children want together, without the node's padding; arrange
    // gives each child its slot (NodeTree::place) within content, the node's slot inside its
    // padding, in the node's units.
    template <typename T>
    concept ArrangingComponent = requires(const T& component, const NodeTree& tree, NodeTree& editable, NodeID node, Rect content) {
        { component.Measure(tree, node) } -> std::same_as<Point>;
        { component.Arrange(editable, node, content) } -> std::same_as<void>;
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
        std::uint32_t IndexOf(std::uint32_t node) const noexcept
        {
            return node < sparse.size() ? sparse[node] : None;
        }

        std::uint32_t OwnerAt(std::uint32_t index) const noexcept
        {
            return owners[index];
        }

        std::size_t GetSize() const noexcept
        {
            return owners.size();
        }

        bool FollowsSurface() const noexcept
        {
            return followsSurface;
        }

        bool Sizes() const noexcept
        {
            return sizes;
        }

    protected:
        ComponentStorage(bool surfaceComponent, bool sizingComponent) noexcept :
            followsSurface(surfaceComponent),
            sizes(sizingComponent)
        {
        }

        friend class NodeTree;

        virtual void RemoveAt(std::uint32_t index) noexcept = 0;

        virtual void DrawAt(std::uint32_t, Painter&, Point) const
        {
        }

        virtual Point MeasureAt(std::uint32_t, const NodeTree&, NodeID) const
        {
            return {};
        }

        virtual Point ContentSizeAt(std::uint32_t, const NodeTree&) const
        {
            return {};
        }

        virtual void ArrangeAt(std::uint32_t, NodeTree&, NodeID, Rect) const
        {
        }

        // Records that index now holds node's component.
        void Own(std::uint32_t node, std::uint32_t index)
        {
            if (node >= sparse.size())
            {
                sparse.resize(node + 1, None);
            }
            sparse[node] = index;
            if (index == owners.size())
            {
                owners.push_back(node);
            }
            else
            {
                owners[index] = node;
            }
        }

        // Forgets node's, whose index the last one's took, which is dropped.
        void Disown(std::uint32_t node, std::uint32_t index) noexcept
        {
            const std::uint32_t last = owners.back();
            owners[index] = last;
            sparse[last] = index;
            owners.pop_back();
            sparse[node] = None;
        }

    private:
        std::vector<std::uint32_t> sparse;
        std::vector<std::uint32_t> owners;
        bool followsSurface;
        bool sizes;
    };

    template <typename T>
    class ComponentArray final : public ComponentStorage
    {
    public:
        ComponentArray() noexcept :
            ComponentStorage(SurfaceComponent<T>, SizingComponent<T>)
        {
        }

        std::span<T> All() noexcept
        {
            return dense;
        }

        std::span<const T> GetAll() const noexcept
        {
            return dense;
        }

        T* Find(std::uint32_t node) noexcept
        {
            const std::uint32_t index = IndexOf(node);
            return index == None ? nullptr : &dense[index];
        }

        const T* Find(std::uint32_t node) const noexcept
        {
            const std::uint32_t index = IndexOf(node);
            return index == None ? nullptr : &dense[index];
        }

    private:
        friend class NodeTree;

        template <typename... Arguments>
        T& Emplace(std::uint32_t node, Arguments&&... arguments)
        {
            const auto index = static_cast<std::uint32_t>(dense.size());
            T& made = dense.emplace_back(std::forward<Arguments>(arguments)...);
            Own(node, index);
            return made;
        }

        void RemoveAt(std::uint32_t index) noexcept override
        {
            const std::uint32_t node = OwnerAt(index);
            if (index + 1 != dense.size())
            {
                dense[index] = std::move(dense.back());
            }
            dense.pop_back();
            Disown(node, index);
        }

        void DrawAt(std::uint32_t index, Painter& painter, Point size) const override
        {
            if constexpr (DrawingComponent<T>)
            {
                dense[index].Draw(painter, size);
            }
        }

        Point ContentSizeAt(std::uint32_t index, const NodeTree& tree) const override
        {
            if constexpr (SizingComponent<T>)
            {
                return dense[index].ContentSize(tree);
            }
            return {};
        }

        Point MeasureAt(std::uint32_t index, const NodeTree& tree, NodeID node) const override
        {
            if constexpr (ArrangingComponent<T>)
            {
                return dense[index].Measure(tree, node);
            }
            return {};
        }

        void ArrangeAt(std::uint32_t index, NodeTree& tree, NodeID node, Rect content) const override
        {
            if constexpr (ArrangingComponent<T>)
            {
                dense[index].Arrange(tree, node, content);
            }
        }

        std::vector<T> dense;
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
        NodeID GetRoot() const noexcept
        {
            return root;
        }

        // A new last child of parent's, filling it, until its layout says otherwise.
        NodeID Create(NodeID parent, std::string_view name = {});
        // Destroys node, its children and their components. Not the root.
        void Destroy(NodeID node);
        // Moves node to just before or after sibling, a child of the same parent, among its
        // siblings: where it is laid out and drawn. False, and nothing moved, where they are
        // not siblings.
        bool MoveBefore(NodeID node, NodeID sibling);
        bool MoveAfter(NodeID node, NodeID sibling);

        bool IsAlive(NodeID node) const noexcept
        {
            return node.Index < nodes.size() && nodes[node.Index].Generation == node.Generation && nodes[node.Index].Alive;
        }

        // The node at index, as a component array's OwnerAt gives it.
        NodeID NodeAt(std::uint32_t index) const noexcept
        {
            return IDOf(index);
        }

        NodeID Parent(NodeID node) const noexcept
        {
            return IDOf(GetRecord(node).Parent);
        }

        NodeID FirstChild(NodeID node) const noexcept
        {
            return IDOf(GetRecord(node).FirstChild);
        }

        NodeID NextSibling(NodeID node) const noexcept
        {
            return IDOf(GetRecord(node).Next);
        }

        const std::string& Name(NodeID node) const noexcept
        {
            return names[node.Index];
        }

        // A descendant of from by its names, as "panel/list/resume", or none.
        NodeID Find(NodeID from, std::string_view path) const noexcept;

        const Layout& GetLayout(NodeID node) const noexcept
        {
            return layouts[node.Index];
        }

        // Lays the tree out again from node up.
        Layout& EditLayout(NodeID node) noexcept
        {
            MarkLayout(node.Index);
            return layouts[node.Index];
        }

        const Transform& GetTransform(NodeID node) const noexcept
        {
            return transforms[node.Index];
        }

        // Transforms node and its children again; lays nothing out.
        Transform& EditTransform(NodeID node) noexcept
        {
            MarkTransform(node.Index);
            return transforms[node.Index];
        }

        // What a node measures where its layout fits its content, without a component that
        // sizes it, its children's aside.
        void SetContentSize(NodeID node, Point size) noexcept;

        // As last laid out: its slot in its parent's units, from the parent slot's origin.
        const Rect& Slot(NodeID node) const noexcept
        {
            return slots[node.Index];
        }

        // Gives child its slot: for an arranging component's arrange.
        void Place(NodeID child, const Rect& slot) noexcept;

        // Places node's children as a node without an arranging component does, each by its
        // own layout within content, in their units: for an arranging component's arrange.
        void Overlay(NodeID node, const Rect& content) noexcept;
        // Places node's absolute children (Layout::Absolute) so: for an arranging component
        // that lays the others out, in its arrange.
        void OverlayAbsolute(NodeID node, const Rect& content) noexcept;

        // The units node's children are in: for a component that starts a space of its own,
        // in its arrange. Transforms node's children again where it changes.
        const ContentSpace& GetContentSpace(NodeID node) const noexcept
        {
            return spaces[node.Index];
        }

        void SetContentSpace(NodeID node, const ContentSpace& space) noexcept;

        // How many of the display's pixels one of node's own units is, as laid out: the
        // surface's, through the content spaces above node. Transforms leave it as it is.
        float UnitPixels(NodeID node) const noexcept;

        // As last updated.
        const Surface& GetSurface() const noexcept
        {
            return surface;
        }

        // What node measured, its margin left out: for an arranging component's measure.
        Point Measured(NodeID node) const noexcept
        {
            return measured[node.Index];
        }

        // As last transformed: its transform to the canvas, its opacity and colour transform,
        // and whether it is drawn.
        const Affine& World(NodeID node) const noexcept
        {
            return worlds[node.Index];
        }

        float Opacity(NodeID node) const noexcept
        {
            return opacities[node.Index];
        }

        const ColourTransform& GetColourTransform(NodeID node) const noexcept
        {
            return colours[node.Index];
        }

        bool IsShown(NodeID node) const noexcept
        {
            return nodes[node.Index].Shown;
        }

        // Attaches a T to node. One drawing component and one arranging component a node at
        // most.
        template <typename T, typename... Arguments>
        T& Add(NodeID node, Arguments&&... arguments)
        {
            ComponentArray<T>& array = GetComponents<T>();
            if (array.Find(node.Index))
            {
                throw std::logic_error("ui: node already has the component");
            }
            const std::uint16_t type = typeOf.at(std::type_index(typeid(T)));
            Record& made = nodes[node.Index];
            if constexpr (DrawingComponent<T>)
            {
                if (made.Drawer != NoType)
                {
                    throw std::logic_error("ui: node already has a drawing component");
                }
                made.Drawer = type;
                drawingChanged = true;
                if constexpr (SizingComponent<T>)
                {
                    MarkLayout(node.Index);
                }
            }
            if constexpr (ArrangingComponent<T>)
            {
                if (made.Arranger != NoType)
                {
                    throw std::logic_error("ui: node already has an arranging component");
                }
                made.Arranger = type;
                MarkLayout(node.Index);
            }
            return array.Emplace(node.Index, std::forward<Arguments>(arguments)...);
        }

        template <typename T>
        const T* GetComponent(NodeID node) const noexcept
        {
            const ComponentArray<T>* array = Find<T>();
            return array ? array->Find(node.Index) : nullptr;
        }

        // node's T to change: draws the tree again, and lays it out again where T arranges or
        // sizes its node.
        template <typename T>
        T* Edit(NodeID node) noexcept
        {
            ComponentArray<T>* array = Find<T>();
            T* const found = array ? array->Find(node.Index) : nullptr;
            if (found)
            {
                drawingChanged = true;
                if constexpr (ArrangingComponent<T> || SizingComponent<T>)
                {
                    MarkLayout(node.Index);
                }
            }
            return found;
        }

        template <typename T>
        void Remove(NodeID node) noexcept
        {
            if (ComponentArray<T>* array = Find<T>())
            {
                if (const std::uint32_t index = array->IndexOf(node.Index); index != ComponentStorage::None)
                {
                    RemoveComponent(typeOf.at(std::type_index(typeid(T))), node.Index, index);
                }
            }
        }

        // Removes every T and forgets the type. A mod whose library unloads, as a reloadable
        // one does, calls it in its Stop for each component type of its own on a tree that
        // outlives it, as its code and the type's name go with the library.
        template <typename T>
        void RemoveAll() noexcept
        {
            if (const auto found = typeOf.find(std::type_index(typeid(T))); found != typeOf.end())
            {
                const std::uint16_t type = found->second;
                typeOf.erase(found);
                DropStorage(type);
            }
        }

        // All of the tree's T, made where it has none yet, to go through in a pass.
        template <typename T>
        ComponentArray<T>& GetComponents()
        {
            const auto [found, inserted] = typeOf.try_emplace(std::type_index(typeid(T)), static_cast<std::uint16_t>(storages.size()));
            if (inserted)
            {
                storages.push_back(std::make_unique<ComponentArray<T>>());
            }
            return static_cast<ComponentArray<T>&>(*storages[found->second]);
        }

        // All of the tree's T, or null where it has none.
        template <typename T>
        const ComponentArray<T>* GetComponents() const noexcept
        {
            return Find<T>();
        }

        // Lays out and transforms what changed, the root covering the surface. True where the
        // drawing changed since it was last drawn.
        bool Update(const Surface& latest);
        // Records the tree's drawing through painter, as last updated.
        void Draw(Painter& painter);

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

        const Record& GetRecord(NodeID node) const noexcept
        {
            return nodes[node.Index];
        }

        NodeID IDOf(std::uint32_t index) const noexcept
        {
            return index == NodeID::NoIndex ? NodeID{} : NodeID{ index, nodes[index].Generation };
        }

        template <typename T>
        ComponentArray<T>* Find() const noexcept
        {
            const auto found = typeOf.find(std::type_index(typeid(T)));
            return found == typeOf.end() ? nullptr : static_cast<ComponentArray<T>*>(storages[found->second].get());
        }

        // Takes node out of its parent's children, and puts it back after previous, or first
        // where none.
        void Unlink(std::uint32_t node) noexcept;
        void Link(std::uint32_t node, std::uint32_t parent, std::uint32_t previous) noexcept;
        bool Siblings(NodeID node, NodeID sibling) const noexcept;
        void RemoveComponent(std::uint16_t type, std::uint32_t node, std::uint32_t index) noexcept;
        // Removes the type's components and its storage, whose slot stays empty.
        void DropStorage(std::uint16_t type) noexcept;
        void MarkLayout(std::uint32_t node) noexcept;
        // Places child by its own layout within content, as overlay does.
        void OverlayChild(std::uint32_t child, const Rect& content) noexcept;
        void MarkTransform(std::uint32_t node) noexcept;
        Point Measure(std::uint32_t node);
        void Arrange(std::uint32_t node);
        void TransformTree(std::uint32_t node, const Affine& parent, float opacity, const ColourTransform& colour, bool shown, bool changed);
        void DrawTree(std::uint32_t node, Painter& painter) const;

        std::vector<Record> nodes;
        std::vector<std::string> names;
        std::vector<Layout> layouts;
        std::vector<Transform> transforms;
        std::vector<Point> contentSizes;
        std::vector<Point> measured;
        std::vector<Rect> slots;
        std::vector<Affine> worlds;
        std::vector<float> opacities;
        std::vector<ColourTransform> colours;
        std::vector<ContentSpace> spaces;
        std::vector<std::uint32_t> free;
        // The children of the nodes being drawn whose children are layered, in the order
        // they are drawn: reused from draw to draw.
        mutable std::vector<std::uint32_t> drawOrder;
        std::vector<std::unique_ptr<ComponentStorage>> storages;
        std::unordered_map<std::type_index, std::uint16_t> typeOf;
        NodeID root;
        Surface surface = { .Size = { -1.f, -1.f } };
        bool drawingChanged = true;
    };
}
