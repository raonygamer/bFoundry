#include <foundry/ui/widgets/Widget.hpp>

#include <foundry/ui/widgets/NodeTemplate.hpp>
#include <foundry/ui/widgets/Tween.hpp>
#include <foundry/ui/widgets/WidgetScene.hpp>

#include <algorithm>
#include <array>

namespace foundry::ui::widgets
{
    Widget::Widget(Key, WidgetScene& scene, Widget* parent, std::string name) :
        m_Scene(scene),
        m_Parent(parent),
        m_Name(std::move(name))
    {
    }

    Widget::~Widget() = default;

    Widget& Widget::addChild(std::string name)
    {
        m_Children.push_back(std::make_shared<Widget>(Key{}, m_Scene, this, std::move(name)));
        return *m_Children.back();
    }

    Widget& Widget::adopt(std::shared_ptr<Widget> tree)
    {
        Widget& adopted = *tree;
        adopted.m_Parent = this;
        m_Children.push_back(std::move(tree));
        if (inScene())
        {
            adopted.join();
        }
        return adopted;
    }

    Widget& Widget::add(const NodeTemplate& made)
    {
        return adopt(made.construct(m_Scene));
    }

    Animation* Widget::animation(std::string_view name) const noexcept
    {
        for (const std::unique_ptr<Component>& component : m_Components)
        {
            auto* const found = dynamic_cast<Animation*>(component.get());
            if (found && !component->m_Removed && found->Name == name)
            {
                return found;
            }
        }
        return nullptr;
    }

    bool Widget::inScene() const noexcept
    {
        const Widget* top = this;
        while (top->m_Parent)
        {
            top = top->m_Parent;
        }
        return top == &m_Scene.root();
    }

    void Widget::join()
    {
        for (const std::unique_ptr<Component>& component : m_Components)
        {
            m_Scene.registerComponent(*component);
        }
        for (const std::shared_ptr<Widget>& child : m_Children)
        {
            child->join();
        }
    }

    Widget* Widget::find(std::string_view path) const noexcept
    {
        const Widget* current = this;
        while (current && !path.empty())
        {
            const std::size_t slash = path.find('/');
            const std::string_view name = path.substr(0, slash);
            path = slash == std::string_view::npos ? std::string_view() : path.substr(slash + 1);
            const auto found = std::ranges::find_if(current->m_Children, [name](const std::shared_ptr<Widget>& child)
            {
                return !child->m_Destroyed && child->m_Name == name;
            });
            current = found == current->m_Children.end() ? nullptr : found->get();
        }
        return const_cast<Widget*>(current);
    }

    void Widget::destroy() noexcept
    {
        m_Destroyed = true;
        m_Scene.m_Sweep = true;
    }

    bool Widget::destroyed() const noexcept
    {
        for (const Widget* widget = this; widget; widget = widget->m_Parent)
        {
            if (widget->m_Destroyed)
            {
                return true;
            }
        }
        return false;
    }

    bool Widget::focused() const noexcept
    {
        return m_Scene.focused() == this;
    }

    void Widget::removeComponent(Component& component) noexcept
    {
        if (component.m_Widget == this)
        {
            component.m_Removed = true;
            m_Scene.m_Sweep = true;
        }
    }

    Tween& Widget::animate(Property property, float value, float seconds, Easing easing)
    {
        return addComponent<Tween>(property, value, seconds, easing);
    }

    float Widget::get(Property property) const noexcept
    {
        switch (property)
        {
        case Property::X:
            return Position.X;
        case Property::Y:
            return Position.Y;
        case Property::Width:
            return Size.X;
        case Property::Height:
            return Size.Y;
        case Property::ScaleX:
            return Scale.X;
        case Property::ScaleY:
            return Scale.Y;
        case Property::Rotation:
            return Rotation;
        case Property::Opacity:
            return Opacity;
        }
        return 0.f;
    }

    void Widget::set(Property property, float value) noexcept
    {
        switch (property)
        {
        case Property::X:
            Position.X = value;
            break;
        case Property::Y:
            Position.Y = value;
            break;
        case Property::Width:
            Size.X = value;
            break;
        case Property::Height:
            Size.Y = value;
            break;
        case Property::ScaleX:
            Scale.X = value;
            break;
        case Property::ScaleY:
            Scale.Y = value;
            break;
        case Property::Rotation:
            Rotation = value;
            break;
        case Property::Opacity:
            Opacity = value;
            break;
        }
    }

    scene::Rect Widget::bounds() const noexcept
    {
        const std::array corners = { m_World.apply({}), m_World.apply({ Size.X, 0.f }), m_World.apply(Size), m_World.apply({ 0.f, Size.Y }) };
        float left = corners[0].X;
        float top = corners[0].Y;
        float right = left;
        float bottom = top;
        for (const Point& corner : corners)
        {
            left = std::min(left, corner.X);
            top = std::min(top, corner.Y);
            right = std::max(right, corner.X);
            bottom = std::max(bottom, corner.Y);
        }
        return { left, top, right - left, bottom - top };
    }

    bool Widget::contains(Point point) const noexcept
    {
        scene::Affine inverse;
        if (!m_World.invert(inverse))
        {
            return false;
        }
        const Point local = inverse.apply(point);
        return local.X >= 0.f && local.Y >= 0.f && local.X < Size.X && local.Y < Size.Y;
    }

    Component& Widget::attach(std::unique_ptr<Component> component)
    {
        Component& attached = *component;
        attached.m_Widget = this;
        m_Components.push_back(std::move(component));
        // A tree not in the scene's yet updates once it is (join).
        if (inScene())
        {
            m_Scene.registerComponent(attached);
        }
        attached.attached();
        return attached;
    }

    void Widget::arrange(const scene::Affine& parent, float opacity, scene::Colour tint, bool shown, Point parentSize)
    {
        for (const std::unique_ptr<Component>& component : m_Components)
        {
            if (component->Enabled && !component->m_Removed)
            {
                component->layout();
            }
        }
        scene::Affine local = scene::Affine::translation(parentSize.scaled(Anchor) + Position);
        if (Rotation != 0.f)
        {
            local = local * scene::Affine::rotation(Rotation);
        }
        local = local * scene::Affine::scaling(Scale) * scene::Affine::translation(Size.scaled(Pivot) * -1.f);
        m_World = parent * local;
        m_WorldOpacity = opacity * Opacity;
        m_WorldTint = scene::tinted(tint, Tint);
        m_Shown = shown && Visible && !m_Destroyed;
        // By Order, keeping the order they were added in among equals: an insertion sort,
        // which allocates nothing and is quick on the few, mostly sorted, children a widget has.
        for (std::size_t index = 1; index < m_Children.size(); ++index)
        {
            for (std::size_t at = index; at > 0 && m_Children[at - 1]->Order > m_Children[at]->Order; --at)
            {
                std::swap(m_Children[at - 1], m_Children[at]);
            }
        }
        for (const std::shared_ptr<Widget>& child : m_Children)
        {
            child->arrange(m_World, m_WorldOpacity, m_WorldTint, m_Shown, Size);
        }
    }

    void Widget::draw(scene::Painter& painter) const
    {
        if (Inline)
        {
            drawTree(painter);
        }
    }

    void Widget::drawTree(scene::Painter& painter) const
    {
        if (!m_Shown)
        {
            return;
        }
        for (const std::unique_ptr<Component>& component : m_Components)
        {
            if (component->Enabled && !component->m_Removed)
            {
                painter.setTransform(m_World);
                painter.setOpacity(m_WorldOpacity);
                painter.setTint(m_WorldTint);
                component->draw(painter);
            }
        }
        for (const std::shared_ptr<Widget>& child : m_Children)
        {
            child->draw(painter);
        }
    }

    void Widget::sweep()
    {
        std::erase_if(m_Children, [](const std::shared_ptr<Widget>& child)
        {
            if (child->m_Destroyed)
            {
                child->forget();
                return true;
            }
            return false;
        });
        std::erase_if(m_Components, [this](const std::unique_ptr<Component>& component)
        {
            if (component->m_Removed)
            {
                component->detached();
                m_Scene.unregisterComponent(*component);
                return true;
            }
            return false;
        });
        for (const std::shared_ptr<Widget>& child : m_Children)
        {
            child->sweep();
        }
    }

    void Widget::forget()
    {
        for (const std::unique_ptr<Component>& component : m_Components)
        {
            component->detached();
            m_Scene.unregisterComponent(*component);
        }
        for (const std::shared_ptr<Widget>& child : m_Children)
        {
            child->forget();
        }
    }
}
