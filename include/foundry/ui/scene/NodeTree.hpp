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

    /// A component that draws from the local origin to the size of its slot.
    ///
    /// @tparam T Candidate for the single drawing role on a node.
    template <typename T>
    concept DrawingComponent = requires(const T& component, Painter& painter, Point size) {
        { component.Draw(painter, size) } -> std::same_as<void>;
    };

    /// A drawing component supplying intrinsic size in place of NodeTree::SetContentSize.
    ///
    /// Editing it or changing the text measurement service schedules new layout.
    ///
    /// @tparam T Drawer to test for content measurement.
    template <typename T>
    concept SizingComponent = DrawingComponent<T> && requires(const T& component, const NodeTree& tree) {
        { component.ContentSize(tree) } -> std::same_as<Point>;
    };

    /// A component that measures its children together and assigns their slots.
    ///
    /// Measure excludes node padding. Arrange receives the padded interior in node coordinates and calls
    /// NodeTree::Place for each child. Without an arranger each child follows its own layout in the same box.
    ///
    /// @tparam T Candidate for the single arranging role on a node.
    template <typename T>
    concept ArrangingComponent = requires(const T& component, const NodeTree& tree, NodeTree& editable, NodeID node, Rect content) {
        { component.Measure(tree, node) } -> std::same_as<Point>;
        { component.Arrange(editable, node, content) } -> std::same_as<void>;
    };

    /// An arranger whose layout follows pixel density or UI scale as well as the assigned slot.
    ///
    /// A surface size change alone schedules layout from the root.
    ///
    /// @tparam T Arranger to test for a true FollowsSurface flag.
    template <typename T>
    concept SurfaceComponent = ArrangingComponent<T> && requires {
        requires T::FollowsSurface;
    };

    /// The components of one type in a tree, dense, each with the index of its node.
    class ComponentStorage
    {
    public:
        static constexpr std::uint32_t None = NodeID::NoIndex; ///< Sentinel for a node without this component type.

        /// Destroys the concrete array and all components it still owns.
        virtual ~ComponentStorage() = default;

        /// Locates a component without consulting the node generation.
        ///
        /// @param node Node index to inspect.
        /// @return Dense index, or None for an unassigned or out-of-range node.
        std::uint32_t IndexOf(std::uint32_t node) const noexcept
        {
            return node < sparse.size() ? sparse[node] : None;
        }

        /// Maps a dense entry back to its node.
        ///
        /// @param index Valid dense component index.
        /// @return Node index suitable for NodeTree::NodeAt.
        std::uint32_t OwnerAt(std::uint32_t index) const noexcept
        {
            return owners[index];
        }

        /// Counts live components.
        ///
        /// @return Number of dense entries, independent of the highest node index.
        std::size_t GetSize() const noexcept
        {
            return owners.size();
        }

        /// Tests for layout dependent on surface scale.
        ///
        /// @return True for arrangers affected by pixel density or UI scale.
        bool FollowsSurface() const noexcept
        {
            return followsSurface;
        }

        /// Tests for intrinsic measurement.
        ///
        /// @return True for drawers that compute the size of their content.
        bool Sizes() const noexcept
        {
            return sizes;
        }

    protected:
        /// Records which surface changes require remeasurement.
        ///
        /// @param surfaceComponent Whether arrangement depends on surface scale.
        /// @param sizingComponent Whether the drawer provides intrinsic dimensions.
        ComponentStorage(bool surfaceComponent, bool sizingComponent) noexcept :
            followsSurface(surfaceComponent),
            sizes(sizingComponent)
        {
        }

        /// Lets the tree invoke component operations through the common interface.
        friend class NodeTree;

        /// Removes a component and repairs the owner lookup.
        ///
        /// @param index Valid dense component index.
        virtual void RemoveAt(std::uint32_t index) noexcept = 0;

        /// Dispatches drawing by dense index with the current painter and slot size, doing nothing for
        /// non-drawers.
        virtual void DrawAt(std::uint32_t, Painter&, Point) const
        {
        }

        /// Measures children by dense index in the supplied tree for the owning node.
        ///
        /// @return Desired content size without padding, zero by default.
        virtual Point MeasureAt(std::uint32_t, const NodeTree&, NodeID) const
        {
            return {};
        }

        /// Measures the indexed component's own content using the tree's surface.
        ///
        /// @return Intrinsic size, zero by default.
        virtual Point ContentSizeAt(std::uint32_t, const NodeTree&) const
        {
            return {};
        }

        /// Gives the indexed arranger the tree, its owning node and the padded content rectangle, doing nothing
        /// by default.
        virtual void ArrangeAt(std::uint32_t, NodeTree&, NodeID, Rect) const
        {
        }

        /// Associates a component with its node in both directions.
        ///
        /// @param node Owner's node index.
        /// @param index New or reassigned dense index.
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

        /// Removes an association after the last component fills the vacated slot.
        ///
        /// @param node Removed owner's node index.
        /// @param index Vacated dense index.
        void Disown(std::uint32_t node, std::uint32_t index) noexcept
        {
            const std::uint32_t last = owners.back();
            owners[index] = last;
            sparse[last] = index;
            owners.pop_back();
            sparse[node] = None;
        }

    private:
        std::vector<std::uint32_t> sparse; ///< Dense indices by node, with None for holes.
        std::vector<std::uint32_t> owners; ///< Owner index for every packed component.
        bool followsSurface;               ///< Whether changes to surface scale invalidate the owners' layout.
        bool sizes;                        ///< Whether changing the surface text service invalidates layout.
    };

    /// Stores one component type contiguously for traversal in a single pass.
    ///
    /// @tparam T Component stored by value and moved on removal.
    /// @note Adding or removing components can invalidate spans, pointers and dense indices.
    template <typename T>
    class ComponentArray final : public ComponentStorage
    {
    public:
        /// Deduces measurement and arrangement dependencies from the component type.
        ComponentArray() noexcept :
            ComponentStorage(SurfaceComponent<T>, SizingComponent<T>)
        {
        }

        /// Opens the packed array for in-place processing.
        ///
        /// @note Use NodeTree::Edit when a change needs layout or drawing invalidation.
        /// @return Mutable view in dense order.
        std::span<T> All() noexcept
        {
            return dense;
        }

        /// Exposes a read-only pass over the components.
        ///
        /// @return Borrowed view in dense order.
        std::span<const T> GetAll() const noexcept
        {
            return dense;
        }

        /// Looks up the owner's component for direct access.
        ///
        /// @param node Owner's node index.
        /// @return Borrowed component or null if absent.
        T* Find(std::uint32_t node) noexcept
        {
            const std::uint32_t index = IndexOf(node);
            return index == None ? nullptr : &dense[index];
        }

        /// Looks up the owner's component for inspection.
        ///
        /// @param node Owner's node index.
        /// @return Borrowed component or null if absent.
        const T* Find(std::uint32_t node) const noexcept
        {
            const std::uint32_t index = IndexOf(node);
            return index == None ? nullptr : &dense[index];
        }

    private:
        /// Restricts insertion and erased dispatch to the owning tree.
        friend class NodeTree;

        /// Constructs the next dense entry and registers its owner.
        ///
        /// @tparam Arguments Types forwarded to the component constructor.
        /// @param node Node index without a component of this type.
        /// @param arguments Constructor arguments in declaration order.
        /// @return Reference to the inserted component.
        template <typename... Arguments>
        T& Emplace(std::uint32_t node, Arguments&&... arguments)
        {
            const auto index = static_cast<std::uint32_t>(dense.size());
            T& made = dense.emplace_back(std::forward<Arguments>(arguments)...);
            Own(node, index);
            return made;
        }

        /// Fills the gap with the last component and updates the owner maps.
        ///
        /// @param index Valid dense component index.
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

        /// Calls the component's drawing operation when supported.
        ///
        /// @param index Valid dense component index.
        /// @param painter Recorder receiving the drawing commands.
        /// @param size Dimensions of the owner's slot.
        void DrawAt(std::uint32_t index, Painter& painter, Point size) const override
        {
            if constexpr (DrawingComponent<T>)
            {
                dense[index].Draw(painter, size);
            }
        }

        /// Queries the component's intrinsic size.
        ///
        /// @param index Valid dense component index.
        /// @param tree Tree supplying layout and surface information.
        /// @return Requested dimensions, zero without a sizing component.
        Point ContentSizeAt(std::uint32_t index, const NodeTree& tree) const override
        {
            if constexpr (SizingComponent<T>)
            {
                return dense[index].ContentSize(tree);
            }
            return {};
        }

        /// Measures the owner's children through its arranger.
        ///
        /// @param index Valid dense component index.
        /// @param tree Tree supplying layout and surface information.
        /// @param node Owner of the arranging component.
        /// @return Content dimensions before padding, zero without an arranger.
        Point MeasureAt(std::uint32_t index, const NodeTree& tree, NodeID node) const override
        {
            if constexpr (ArrangingComponent<T>)
            {
                return dense[index].Measure(tree, node);
            }
            return {};
        }

        /// Lays out the owner's children if this type supports arrangement.
        ///
        /// @param index Valid dense component index.
        /// @param tree Tree supplying layout and surface information.
        /// @param node Owner of the arranging component.
        /// @param content Available rectangle inside the padding.
        void ArrangeAt(std::uint32_t index, NodeTree& tree, NodeID node, Rect content) const override
        {
            if constexpr (ArrangingComponent<T>)
            {
                dense[index].Arrange(tree, node, content);
            }
        }

        std::vector<T> dense; ///< Packed values in the same order as ComponentStorage::OwnerAt.
    };

    /// Owns a scene's hierarchy in parallel arrays and packs components separately by type.
    ///
    /// Update measures changed branches bottom up, arranges them top down and propagates visual transforms. Draw
    /// records parents before their children. Editing visual state marks the recording for renewal, so unchanged
    /// frames can reuse it.
    ///
    /// @note Use only on the title's thread. Pass live handles from this tree unless a method checks them. Keep
    ///       handles across edits and reacquire references after structural changes.
    class FOUNDRY_API NodeTree
    {
    public:
        /// Creates the permanent root with no children.
        NodeTree();
        /// Releases every node and its components.
        ~NodeTree();
        /// Keeps node identities local to one tree.
        NodeTree(const NodeTree&) = delete;
        /// Prevents replacing the tree behind live handles.
        NodeTree& operator=(const NodeTree&) = delete;

        /// Locates the node that covers the surface.
        ///
        /// @return Root handle valid for the lifetime of this tree.
        NodeID GetRoot() const noexcept
        {
            return root;
        }

        /// Appends a child that fills its parent until its layout changes.
        ///
        /// @param parent Live parent in this tree.
        /// @param name Optional copied name used in relative paths.
        /// @return Handle to the new node.
        NodeID Create(NodeID parent, std::string_view name = {});
        /// Recursively releases the node's children and components, invalidating their handles.
        ///
        /// @param node Subtree root, ignored if stale or the permanent root.
        void Destroy(NodeID node);
        /// Moves a node directly before a sibling for layout and equal-layer drawing.
        ///
        /// @param node Live node in this tree.
        /// @param sibling Reference node in the same child list.
        /// @return False without changes unless both are distinct live siblings.
        bool MoveBefore(NodeID node, NodeID sibling);
        /// Moves a node directly after a sibling for layout and equal-layer drawing.
        ///
        /// @param node Live node in this tree.
        /// @param sibling Reference node in the same child list.
        /// @return False without changes unless both are distinct live siblings.
        bool MoveAfter(NodeID node, NodeID sibling);

        /// Checks bounds, generation and occupancy.
        ///
        /// @param node Possibly empty or stale handle from this tree.
        /// @return True if the handle still designates the same live slot.
        bool IsAlive(NodeID node) const noexcept
        {
            return node.Index < nodes.size() && nodes[node.Index].Generation == node.Generation && nodes[node.Index].Alive;
        }

        /// Resolves a component owner's index.
        ///
        /// @param index Valid owner index from ComponentStorage::OwnerAt or NoIndex.
        /// @return Handle with the slot's current generation, or empty for NoIndex.
        NodeID NodeAt(std::uint32_t index) const noexcept
        {
            return IDOf(index);
        }

        /// Follows the link up the tree.
        ///
        /// @param node Live node in this tree.
        /// @return Parent handle, empty for the root.
        NodeID Parent(NodeID node) const noexcept
        {
            return IDOf(GetRecord(node).Parent);
        }

        /// Begins traversal in layout order.
        ///
        /// @param node Live node in this tree.
        /// @return First child, empty for a leaf.
        NodeID FirstChild(NodeID node) const noexcept
        {
            return IDOf(GetRecord(node).FirstChild);
        }

        /// Advances traversal in layout order.
        ///
        /// @param node Live node in this tree.
        /// @return Following sibling, empty at the end.
        NodeID NextSibling(NodeID node) const noexcept
        {
            return IDOf(GetRecord(node).Next);
        }

        /// Reads a node's local path segment.
        ///
        /// @param node Live node in this tree.
        /// @return Stored name, possibly empty.
        const std::string& Name(NodeID node) const noexcept
        {
            return names[node.Index];
        }

        /// Follows a relative path using the first match at each level.
        ///
        /// @param from Starting node.
        /// @param path Slash-separated child names such as panel/list/resume.
        /// @return Located node, the starting node for an empty path, or an empty handle if unresolved.
        NodeID Find(NodeID from, std::string_view path) const noexcept;

        /// Inspects the rules for sizing and positioning a node.
        ///
        /// @param node Live node in this tree.
        /// @return Borrowed layout before measurement.
        const Layout& GetLayout(NodeID node) const noexcept
        {
            return layouts[node.Index];
        }

        /// Schedules layout from the node up to the root.
        ///
        /// @param node Live node in this tree.
        /// @return Layout to edit before the next update.
        Layout& EditLayout(NodeID node) noexcept
        {
            MarkLayout(node.Index);
            return layouts[node.Index];
        }

        /// Inspects visual changes relative to the slot.
        ///
        /// @param node Live node in this tree.
        /// @return Borrowed local transform.
        const Transform& GetTransform(NodeID node) const noexcept
        {
            return transforms[node.Index];
        }

        /// Schedules a visual update for the subtree without requesting layout.
        ///
        /// @param node Live node in this tree.
        /// @return Transform to edit before the next update.
        Transform& EditTransform(NodeID node) noexcept
        {
            MarkTransform(node.Index);
            return transforms[node.Index];
        }

        /// Supplies intrinsic content dimensions when no drawing component measures them.
        ///
        /// @param node Live node whose children may still require more space.
        /// @param size Unpadded size in node units.
        void SetContentSize(NodeID node, Point size) noexcept;

        /// Reads the result of the last arrangement.
        ///
        /// @param node Live node in this tree.
        /// @return Rectangle in the parent's child coordinates.
        const Rect& Slot(NodeID node) const noexcept
        {
            return slots[node.Index];
        }

        /// Assigns a slot during arrangement, scheduling child layout if it resized.
        ///
        /// @param child Live child being arranged.
        /// @param slot Rectangle in its parent's child coordinates.
        void Place(NodeID child, const Rect& slot) noexcept;

        /// Places all children independently by their layouts, as for a node without an arranger.
        ///
        /// @param node Live node in this tree.
        /// @param content Available rectangle inside the padding.
        void Overlay(NodeID node, const Rect& content) noexcept;
        /// Places only children excluded from the parent's normal arrangement.
        ///
        /// @param node Live node in this tree.
        /// @param content Available rectangle inside the padding.
        void OverlayAbsolute(NodeID node, const Rect& content) noexcept;

        /// Reads the coordinate system established by an arranger.
        ///
        /// @param node Live node in this tree.
        /// @return Origin and scale used for the node's children.
        const ContentSpace& GetContentSpace(NodeID node) const noexcept
        {
            return spaces[node.Index];
        }

        /// Changes the child coordinate system during arrangement, scheduling new transforms when needed.
        ///
        /// @param node Owner of the child space.
        /// @param space Origin and positive uniform scale in node units.
        void SetContentSpace(NodeID node, const ContentSpace& space) noexcept;

        /// Converts a layout unit through all enclosing content spaces.
        ///
        /// @param node Live node in this tree.
        /// @return Display pixels per node unit before visual transforms.
        float UnitPixels(NodeID node) const noexcept;

        /// Reads the current layout environment.
        ///
        /// @return Surface supplied to the latest update.
        const Surface& GetSurface() const noexcept
        {
            return surface;
        }

        /// Reads a child's requested extent during parent measurement.
        ///
        /// @param node Live node in this tree.
        /// @return Size including padding but excluding margin.
        Point Measured(NodeID node) const noexcept
        {
            return measured[node.Index];
        }

        /// Reads the last composed transform.
        ///
        /// @param node Live node in this tree.
        /// @return Mapping from node coordinates to the canvas.
        const Affine& World(NodeID node) const noexcept
        {
            return worlds[node.Index];
        }

        /// Reads the last cumulative fade.
        ///
        /// @param node Live node in this tree.
        /// @return Product of local and ancestor opacities.
        float Opacity(NodeID node) const noexcept
        {
            return opacities[node.Index];
        }

        /// Reads the last composed RGB adjustment.
        ///
        /// @param node Live node in this tree.
        /// @return Node adjustment followed by ancestor adjustments.
        const ColourTransform& GetColourTransform(NodeID node) const noexcept
        {
            return colours[node.Index];
        }

        /// Tests the last inherited visibility flag.
        ///
        /// @param node Live node in this tree.
        /// @return True when the node and its ancestors were visible, independent of clipping or opacity.
        bool IsShown(NodeID node) const noexcept
        {
            return nodes[node.Index].Shown;
        }

        /// Constructs a component on a node and invalidates the affected passes.
        ///
        /// @throws std::logic_error If the type is already present or a second drawer or arranger is requested.
        /// @tparam T Component type.
        /// @tparam Arguments Types forwarded to the component constructor.
        /// @param node Live node in this tree.
        /// @param arguments Constructor arguments in declaration order.
        /// @return New component, borrowed until storage changes.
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

        /// Looks up a component without creating storage.
        ///
        /// @tparam T Component type.
        /// @param node Live node in this tree.
        /// @return Borrowed component, or null if absent.
        template <typename T>
        const T* GetComponent(NodeID node) const noexcept
        {
            const ComponentArray<T>* array = Find<T>();
            return array ? array->Find(node.Index) : nullptr;
        }

        /// Requests a redraw and, for sizing or arranging components, a new layout.
        ///
        /// @tparam T Component type.
        /// @param node Live node in this tree.
        /// @return Component to change before the next update, or null if absent.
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

        /// Detaches a component if present and invalidates the affected passes.
        ///
        /// @tparam T Component type.
        /// @param node Live node in this tree.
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

        /// Removes every component of one type and forgets its storage and type information.
        ///
        /// @note Reloadable mods must call this in Stop for each of their types on any tree that outlives the
        ///       library, before its code and type names disappear.
        /// @tparam T Component type.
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

        /// Provides packed access for a pass, allocating storage on first use.
        ///
        /// @tparam T Component type.
        /// @return Array owned by the tree until RemoveAll for this type or tree destruction.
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

        /// Inspects registered storage without allocating.
        ///
        /// @tparam T Component type.
        /// @return Borrowed array, or null if this type has no storage.
        template <typename T>
        const ComponentArray<T>* GetComponents() const noexcept
        {
            return Find<T>();
        }

        /// Fits the root to the surface and recomputes changed layout and transforms.
        ///
        /// @param latest New surface, borrowing its metrics service.
        /// @return True if the drawing changed since Draw last recorded it.
        bool Update(const Surface& latest);
        /// Records the last updated tree, resets the painter's transform, opacity and RGB adjustment, and clears
        /// the redraw flag.
        ///
        /// @param painter Recorder receiving the drawing commands.
        void Draw(Painter& painter);

    private:
        static constexpr std::uint16_t NoType = 0xFFFF; ///< Sentinel for an unassigned component role.

        /// Tree links, component roles and incremental update state of one slot.
        struct Record
        {
            std::uint32_t Generation = 0;               ///< Counter advanced on destruction to invalidate old handles.
            std::uint32_t Parent = NodeID::NoIndex;     ///< Enclosing node index, absent on the root.
            std::uint32_t FirstChild = NodeID::NoIndex; ///< Beginning of the sibling list.
            std::uint32_t LastChild = NodeID::NoIndex;  ///< End of the sibling list for constant-time appends.
            std::uint32_t Previous = NodeID::NoIndex;   ///< Preceding sibling in layout order.
            std::uint32_t Next = NodeID::NoIndex;       ///< Following sibling in layout order.
            std::uint16_t Drawer = NoType;              ///< Storage index supplying this node's visual content.
            std::uint16_t Arranger = NoType;            ///< Storage index assigning slots to the children.
            bool Alive = false;                         ///< Whether this slot belongs to a live node.
            bool Shown = true;                          ///< Visibility after applying ancestor visibility.
            /// Its layout changed, or one of its descendants'.
            bool LayoutChanged = false;
            /// Its slot or transform changed, or one of its descendants'.
            bool TransformChanged = false;
            bool OwnTransformChanged = false; ///< Whether this node's local change must propagate through its subtree.
        };

        /// Reads the links and update flags without checking the generation.
        ///
        /// @param node Live node in this tree.
        /// @return Record for the supplied slot.
        const Record& GetRecord(NodeID node) const noexcept
        {
            return nodes[node.Index];
        }

        /// Combines a slot with its current generation.
        ///
        /// @param index In-range index or NoIndex.
        /// @return Current handle, empty for NoIndex.
        NodeID IDOf(std::uint32_t index) const noexcept
        {
            return index == NodeID::NoIndex ? NodeID{} : NodeID{ index, nodes[index].Generation };
        }

        /// Finds the registered storage for a component type.
        ///
        /// @tparam T Component type.
        /// @return Tree-owned array, null before registration or after removal.
        template <typename T>
        ComponentArray<T>* Find() const noexcept
        {
            const auto found = typeOf.find(std::type_index(typeid(T)));
            return found == typeOf.end() ? nullptr : static_cast<ComponentArray<T>*>(storages[found->second].get());
        }

        /// Removes a non-root node from the sibling chain while retaining its parent index.
        ///
        /// @param node Live node index.
        void Unlink(std::uint32_t node) noexcept;
        /// Inserts an unlinked node into a parent's child list.
        ///
        /// @param node Node index to insert.
        /// @param parent Index of the receiving parent.
        /// @param previous Preceding sibling index, NoIndex to prepend.
        void Link(std::uint32_t node, std::uint32_t parent, std::uint32_t previous) noexcept;
        /// Validates the pair for an in-place reorder.
        ///
        /// @param node Live node in this tree.
        /// @param sibling Reference node in the same child list.
        /// @return True for distinct live siblings below the root.
        bool Siblings(NodeID node, NodeID sibling) const noexcept;
        /// Clears any visual or arrangement roles before packing the remaining components.
        ///
        /// @param type Registered storage index.
        /// @param node Live node index.
        /// @param index Valid dense component index.
        void RemoveComponent(std::uint16_t type, std::uint32_t node, std::uint32_t index) noexcept;
        /// Removes the type's components and leaves its storage slot vacant.
        ///
        /// @param type Registered storage index.
        void DropStorage(std::uint16_t type) noexcept;
        /// Marks a node and its ancestor path for measurement and arrangement.
        ///
        /// @param node Live node index.
        void MarkLayout(std::uint32_t node) noexcept;
        /// Resolves one child's margins, dimensions and alignment inside a content box.
        ///
        /// @param child Child index.
        /// @param content Available rectangle in child units.
        void OverlayChild(std::uint32_t child, const Rect& content) noexcept;
        /// Schedules propagation from this node and marks the ancestor path to revisit.
        ///
        /// @param node Live node index.
        void MarkTransform(std::uint32_t node) noexcept;
        /// Recursively refreshes changed intrinsic sizes and reuses clean branches.
        ///
        /// @param node Live node index.
        /// @return Bounded request including padding and excluding margins.
        Point Measure(std::uint32_t node);
        /// Assigns child slots inside the padding, revisiting resized or edited subtrees.
        ///
        /// @param node Live node index.
        void Arrange(std::uint32_t node);
        /// Propagates visual state and skips branches with no inherited or local changes.
        ///
        /// @param node Subtree root index.
        /// @param parent Mapping from the parent's child space to the canvas.
        /// @param opacity Inherited alpha factor.
        /// @param colour Inherited RGB adjustment.
        /// @param shown Whether every ancestor is visible.
        /// @param changed Whether inherited changes require updating the whole subtree.
        void TransformTree(std::uint32_t node, const Affine& parent, float opacity, const ColourTransform& colour, bool shown, bool changed);
        /// Records visible content under nested clips, drawing children by layer and preserving order on ties.
        ///
        /// @param node Live node index.
        /// @param painter Recorder receiving the drawing commands.
        void DrawTree(std::uint32_t node, Painter& painter) const;

        std::vector<Record> nodes;            ///< Occupancy, links and update flags by node index.
        std::vector<std::string> names;       ///< Local path segments copied at creation.
        std::vector<Layout> layouts;          ///< Requested sizes and alignment by node.
        std::vector<Transform> transforms;    ///< Local visual state relative to each slot.
        std::vector<Point> contentSizes;      ///< Explicit fallback sizes for nodes without a sizing component.
        std::vector<Point> measured;          ///< Cached intrinsic size requests before margins.
        std::vector<Rect> slots;              ///< Assigned rectangles in parent content coordinates.
        std::vector<Affine> worlds;           ///< Cached local-to-canvas mappings.
        std::vector<float> opacities;         ///< Inherited alpha factors including each node's own fade.
        std::vector<ColourTransform> colours; ///< Composed RGB transforms through the ancestor chain.
        std::vector<ContentSpace> spaces;     ///< Child coordinate systems established during arrangement.
        std::vector<std::uint32_t> free;      ///< Vacant indices available for reuse.
        /// Reusable scratch indices for layered children in stable drawing order.
        mutable std::vector<std::uint32_t> drawOrder;
        /// Owned dense arrays, leaving holes for dropped component types.
        std::vector<std::unique_ptr<ComponentStorage>> storages;
        /// Runtime type to storage index for registered components.
        std::unordered_map<std::type_index, std::uint16_t> typeOf;
        NodeID root; ///< Permanent starting point for layout and drawing.
        /// Most recent layout inputs, initially an invalid size to force layout.
        Surface surface = { .Size = { -1.f, -1.f } };
        bool drawingChanged = true; ///< Whether a scene needs to record the tree again.
    };
}
