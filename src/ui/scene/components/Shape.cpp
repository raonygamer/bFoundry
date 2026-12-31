#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Shape.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    static_assert(SizingComponent<Shape>, "Shape must draw and size its node: NodeTree finds it by these member functions' names");

    Point Shape::ContentSize(const NodeTree&) const
    {
        const Rect bounds = Figure ? Figure->GetBounds() : Rect();
        return { Natural.X > 0.f ? Natural.X : bounds.X + bounds.Width, Natural.Y > 0.f ? Natural.Y : bounds.Y + bounds.Height };
    }

    void Shape::Draw(Painter& painter, Point size) const
    {
        const Point scale = { Natural.X > 0.f ? size.X / Natural.X : 1.f, Natural.Y > 0.f ? size.Y / Natural.Y : 1.f };
        painter.Fill(Figure, {}, scale, Tint);
    }
}
