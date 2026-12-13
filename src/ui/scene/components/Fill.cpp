#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Fill.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    static_assert(DrawingComponent<Fill>, "Fill must draw its node: NodeTree finds it by these member functions' names");

    void Fill::Draw(Painter& painter, Point size) const
    {
        painter.Rectangle({ 0.f, 0.f, size.X, size.Y }, Tint);
    }
}
