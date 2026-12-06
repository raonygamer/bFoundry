#pragma once

#include <foundry/Export.hpp>

#include <memory>

namespace foundry::ui::widgets
{
    class Widget;
    class WidgetScene;

    // A kind of widget tree, built whole each time it is constructed: its root and the
    // children, components and animations under it, of which other templates may build
    // parts. Subclassed by the runtime and by mods. See docs/ui-scenes.md.
    class FOUNDRY_API NodeTemplate
    {
    public:
        virtual ~NodeTemplate() = default;

        // A new tree of scene's widgets, outside the scene's until a widget adopts it
        // (Widget::adopt, Widget::add): its components update once it is in.
        virtual std::shared_ptr<Widget> construct(WidgetScene& scene) const = 0;

    protected:
        NodeTemplate() = default;
        NodeTemplate(const NodeTemplate&) = default;
        NodeTemplate& operator=(const NodeTemplate&) = default;
    };
}
