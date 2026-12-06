#include <foundry/ui/widgets/Label.hpp>

#include <foundry/ui/widgets/Widget.hpp>

namespace foundry::ui::widgets
{
    void Label::draw(scene::Painter& painter)
    {
        const Widget& owner = widget();
        const float x = Align == scene::TextAlign::Left ? 0.f : Align == scene::TextAlign::Centre ? owner.Size.X * 0.5f
                                                                                                  : owner.Size.X;
        const float y = (owner.Size.Y - Size) * 0.5f;
        painter.text(Text, { x, y }, Size, FocusedColour && owner.focused() ? *FocusedColour : Colour, Align, Shadow);
    }
}
