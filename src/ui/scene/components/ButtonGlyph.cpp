#include <foundry/ui/scene/components/ButtonGlyph.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    Point ButtonGlyph::contentSize(const NodeTree&) const
    {
        return Natural;
    }

    void ButtonGlyph::draw(Painter& painter, Point size) const
    {
        painter.glyph(Button, Key, { (size.X - Natural.X) * 0.5f, (size.Y - Natural.Y) * 0.5f, Natural.X, Natural.Y }, Tint);
    }
}
