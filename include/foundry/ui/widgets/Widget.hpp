#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/Component.hpp>

#include <concepts>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace foundry::ui::widgets
{
    class NodeTemplate;
    class Tween;
    class Widget;
    class WidgetScene;

    // A widget that may be gone: empty once it is destroyed. Hold widgets across frames
    // through these.
    class WidgetRef
    {
    public:
        WidgetRef() = default;

        Widget* get() const noexcept
        {
            return m_Widget.lock().get();
        }

        Widget* operator->() const noexcept
        {
            return get();
        }

        explicit operator bool() const noexcept
        {
            return get() != nullptr;
        }

    private:
        friend class Widget;

        explicit WidgetRef(std::weak_ptr<Widget> widget) noexcept :
            m_Widget(std::move(widget))
        {
        }

        std::weak_ptr<Widget> m_Widget;
    };

    // A node of a WidgetScene's tree: a rectangle placed in its parent's, with the components
    // that draw it and give it its behaviour. Owned by its parent; its fields take effect
    // each frame, as the scene lays out and transforms the whole tree. See
    // docs/ui-scenes.md.
    class FOUNDRY_API Widget final : public std::enable_shared_from_this<Widget>
    {
        struct Key
        {
            explicit Key() = default;
        };

    public:
        using Point = scene::Point;

        Widget(Key, WidgetScene& scene, Widget* parent, std::string name);
        ~Widget();
        Widget(const Widget&) = delete;
        Widget& operator=(const Widget&) = delete;

        // From the anchor point, in the parent's units.
        Point Position;
        Point Size;
        // The point of the parent's rectangle Position starts from, 0 to 1 on each axis.
        Point Anchor;
        // The point of its own rectangle on Position, which it scales and rotates around.
        Point Pivot;
        Point Scale = { 1.f, 1.f };
        // In radians.
        float Rotation = 0.f;
        // Multiplied down the tree, as Tint is.
        float Opacity = 1.f;
        scene::Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        // Hidden widgets and their children are not drawn, hit or focused; their components
        // still update.
        bool Visible = true;
        // Among its siblings, lower first; equal ones keep the order they were added in.
        std::int32_t Order = 0;
        // Whether it is drawn with its parent's tree; false where something else draws it in
        // its place (drawTree), as a MovieClip draws the widget standing in for one of its
        // clips.
        bool Inline = true;

        const std::string& name() const noexcept
        {
            return m_Name;
        }

        WidgetScene& scene() const noexcept
        {
            return m_Scene;
        }

        Widget* parent() const noexcept
        {
            return m_Parent;
        }

        std::size_t childCount() const noexcept
        {
            return m_Children.size();
        }

        Widget& child(std::size_t index) const noexcept
        {
            return *m_Children[index];
        }

        Widget& addChild(std::string name = {});
        // Makes tree, one of the scene's not in its tree (WidgetScene::create,
        // NodeTemplate::construct), its last child.
        Widget& adopt(std::shared_ptr<Widget> tree);
        // Constructs one of made's trees as its last child.
        Widget& add(const NodeTemplate& made);
        // A descendant by its names, as "panel/list/resume", or null.
        Widget* find(std::string_view path) const noexcept;
        // Takes it and its children away once the scene's update ends; from then on it is
        // neither drawn, hit nor focused.
        void destroy() noexcept;

        bool destroyed() const noexcept;

        WidgetRef ref()
        {
            return WidgetRef(weak_from_this());
        }

        // Whether the scene's focus is on it.
        bool focused() const noexcept;

        // Anchor and Pivot at the same point, which places it there in its parent; and Size.
        Widget& place(Point anchor, Point size) noexcept
        {
            Anchor = anchor;
            Pivot = anchor;
            Size = size;
            return *this;
        }

        Widget& at(Point position) noexcept
        {
            Position = position;
            return *this;
        }

        Widget& size(Point size) noexcept
        {
            Size = size;
            return *this;
        }

        template <std::derived_from<Component> T, typename... Arguments>
        T& addComponent(Arguments&&... arguments)
        {
            return static_cast<T&>(attach(std::make_unique<T>(std::forward<Arguments>(arguments)...)));
        }

        // The first T attached, or null.
        template <typename T>
        T* component() const noexcept
        {
            for (const std::unique_ptr<Component>& component : m_Components)
            {
                if (!component->m_Removed)
                {
                    if (T* const found = dynamic_cast<T*>(component.get()))
                    {
                        return found;
                    }
                }
            }
            return nullptr;
        }

        // Detaches it once the scene's update ends; it is not run from now on.
        void removeComponent(Component& component) noexcept;

        // Its Animation named name, or null.
        Animation* animation(std::string_view name) const noexcept;

        // Moves property to value over seconds, then calls the tween's OnDone.
        Tween& animate(Property property, float value, float seconds, Easing easing = Easing::OutCubic);

        float get(Property property) const noexcept;
        void set(Property property, float value) noexcept;

        // As last laid out: its transform to the canvas, and whether it shows.
        const scene::Affine& world() const noexcept
        {
            return m_World;
        }

        bool shown() const noexcept
        {
            return m_Shown;
        }

        // Draws it and its children as last laid out, Inline or not.
        void drawTree(scene::Painter& painter) const;

        // Where it is on the canvas, as the box around its transformed rectangle.
        scene::Rect bounds() const noexcept;
        // Whether point, on the canvas, is in its rectangle.
        bool contains(Point point) const noexcept;

    private:
        friend class WidgetScene;

        Component& attach(std::unique_ptr<Component> component);
        // Whether its tree is the scene's.
        bool inScene() const noexcept;
        // Lays it and its children out, and transforms them, from its parent's.
        void arrange(const scene::Affine& parent, float opacity, scene::Colour tint, bool shown, Point parentSize);
        void draw(scene::Painter& painter) const;
        // Takes away its destroyed children and removed components.
        void sweep();
        void forget();
        // Its components and its children's join the scene's.
        void join();

        WidgetScene& m_Scene;
        Widget* m_Parent;
        std::string m_Name;
        std::vector<std::shared_ptr<Widget>> m_Children;
        std::vector<std::unique_ptr<Component>> m_Components;
        bool m_Destroyed = false;
        scene::Affine m_World;
        float m_WorldOpacity = 1.f;
        scene::Colour m_WorldTint = { 1.f, 1.f, 1.f, 1.f };
        bool m_Shown = true;
    };
}
