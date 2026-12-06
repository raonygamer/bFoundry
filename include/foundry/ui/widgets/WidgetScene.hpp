#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Scene.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <functional>
#include <memory>
#include <vector>

namespace foundry::ui::widgets
{
    class Selectable;

    // A scene of widgets: a tree under a root that covers the canvas, laid out, transformed,
    // updated and drawn each frame, with the focus moved between its Selectable widgets by
    // the menu actions and the pointer. Used as it is or subclassed. See docs/ui-scenes.md.
    class FOUNDRY_API WidgetScene : public scene::Scene
    {
    public:
        WidgetScene();
        ~WidgetScene() override;

        Widget& root() noexcept
        {
            return *m_Root;
        }

        // A widget of the scene's outside its tree, to build a tree under before a widget
        // adopts it (Widget::adopt), as NodeTemplate::construct does.
        std::shared_ptr<Widget> create(std::string name = {});

        // The focused widget, or null.
        Widget* focused() const noexcept;
        // Moves the focus to widget, a selectable one, or nowhere.
        void focus(Widget* widget);

        // Run by Back; without one, Back closes the scene.
        std::function<void()> OnBack;

    protected:
        // Once, as the scene first enters, to build its widgets under root.
        virtual void build(Widget&)
        {
        }

        // Each frame, before the widgets update.
        virtual void step(const scene::FrameTime&, scene::SceneInput&)
        {
        }

        // Builds the widgets once; a subclass that overrides it calls it.
        void enter() override;
        void update(const scene::FrameTime& time, scene::SceneInput& input) final;
        void draw(scene::Painter& painter, const scene::FrameTime& time) final;

    private:
        friend class Widget;

        void registerComponent(Component& component);
        void unregisterComponent(const Component& component) noexcept;
        // Lays out and transforms the tree as it is now.
        void arrange();
        void navigate(scene::SceneInput& input);
        Widget* hit(scene::Point point) const;
        void selectables(Widget& widget, std::vector<Widget*>& found) const;
        Selectable* selectable(Widget* widget) const noexcept;

        std::shared_ptr<Widget> m_Root;
        // Every component, in the order attached, updated in that order.
        std::vector<Component*> m_Components;
        WidgetRef m_Focus;
        bool m_Built = false;
        bool m_Sweep = false;
        // Reused for the focus's search.
        std::vector<Widget*> m_Candidates;
    };
}
