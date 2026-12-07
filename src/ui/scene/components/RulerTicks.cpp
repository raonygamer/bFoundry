#include <foundry/ui/scene/components/RulerTicks.hpp>

#include <foundry/ui/scene/Painter.hpp>

namespace foundry::ui::scene
{
    void RulerTicks::draw(Painter& painter, Point size) const
    {
        if (Spacing <= 0.f)
        {
            return;
        }
        const auto tick = [&](float y, float length)
        {
            if (y <= size.Y)
            {
                painter.rectangle({ Leftward ? size.X - length : 0.f, y - Thickness / 2.f, length, Thickness }, Tint);
            }
        };
        for (float y = 0.f; y <= size.Y; y += Spacing)
        {
            tick(y, Long);
            tick(y + Spacing / 2.f, Short);
        }
    }
}
