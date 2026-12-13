#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/ButtonGlyph.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    static_assert(SizingComponent<ButtonGlyph>, "ButtonGlyph must draw and size its node: NodeTree finds it by these member functions' names");

    Point ButtonGlyph::ContentSize(const NodeTree&) const
    {
        return Natural;
    }

    void ButtonGlyph::Draw(Painter& painter, Point size) const
    {
        painter.Glyph(Button, Key, { (size.X - Natural.X) * 0.5f, (size.Y - Natural.Y) * 0.5f, Natural.X, Natural.Y }, Tint);
    }
}
