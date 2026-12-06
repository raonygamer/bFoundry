#include <foundry/ui/widgets/Shapes.hpp>

#include <foundry/ui/widgets/Widget.hpp>

namespace foundry::ui::widgets
{
    void Fill::draw(scene::Painter& painter)
    {
        const Widget& owner = widget();
        painter.rectangle({ 0.f, 0.f, owner.Size.X, owner.Size.Y }, FocusedColour && owner.focused() ? *FocusedColour : Colour);
    }

    void Outline::draw(scene::Painter& painter)
    {
        const Widget& owner = widget();
        painter.outline({ 0.f, 0.f, owner.Size.X, owner.Size.Y }, FocusedColour && owner.focused() ? *FocusedColour : Colour, Thickness);
    }
}
