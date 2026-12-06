#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/scene/Scene.hpp>
#include <foundry/ui/scene/SceneInput.hpp>

namespace foundry::ui::widgets
{
    class Widget;
    class WidgetScene;

    // What a widget looks like or does, attached to it: subclassed by the runtime and by
    // mods, owned by its widget. See docs/ui-scenes.md.
    class FOUNDRY_API Component
    {
    public:
        virtual ~Component();
        Component(const Component&) = delete;
        Component& operator=(const Component&) = delete;

        Widget& widget() const noexcept
        {
            return *m_Widget;
        }

        WidgetScene& scene() const noexcept;

        // A disabled component is not updated, drawn or laid out.
        bool Enabled = true;

    protected:
        Component() = default;

        virtual void attached()
        {
        }

        virtual void detached()
        {
        }

        // Each frame before the widget's children are laid out: sets their positions and
        // sizes, and the widget's own size where it follows them.
        virtual void layout()
        {
        }

        // Each frame, in the order components were attached, before the scene moves the
        // focus with what input they leave.
        virtual void update(const scene::FrameTime&, scene::SceneInput&)
        {
        }

        // In the widget's own space, from (0, 0) to its Size.
        virtual void draw(scene::Painter&)
        {
        }

    private:
        friend class Widget;
        friend class WidgetScene;

        Widget* m_Widget = nullptr;
        bool m_Removed = false;
    };
}
