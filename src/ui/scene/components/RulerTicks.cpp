#include <foundry/ui/scene/components/RulerTicks.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <cmath>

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
            if (y >= 0.f && y <= size.Y)
            {
                painter.rectangle({ Leftward ? size.X - length : 0.f, y - Thickness / 2.f, length, Thickness }, Tint);
            }
        };
        // From the last long tick above the top, so that the short one below it shows.
        float first = std::fmod(Offset, Spacing);
        if (first > 0.f)
        {
            first -= Spacing;
        }
        for (float y = first; y <= size.Y; y += Spacing)
        {
            tick(y, Long);
            tick(y + Spacing / 2.f, Short);
        }
    }
}
