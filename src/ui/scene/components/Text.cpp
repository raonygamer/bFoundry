#include <foundry/ui/scene/components/Text.hpp>

#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    Point Text::contentSize(const NodeTree& tree) const
    {
        const TextMeasure* const measure = tree.surface().Text;
        return { measure && !Value.empty() ? measure->width(Value, Size, Font) : 0.f, Size };
    }

    void Text::draw(Painter& painter, Point size) const
    {
        if (Value.empty())
        {
            return;
        }
        const float width = Align.X != 0.f ? painter.measure(Value, Size, Font) : 0.f;
        painter.text(Value, { Align.X * (size.X - width), Align.Y * (size.Y - Size) }, Size, Tint, TextAlign::Left, Shadow, Font);
    }
}
