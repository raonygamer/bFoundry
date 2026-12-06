#include <foundry/ui/scene/components/Fill.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    void Fill::draw(Painter& painter, Point size) const
    {
        painter.rectangle({ 0.f, 0.f, size.X, size.Y }, Tint);
    }
}
