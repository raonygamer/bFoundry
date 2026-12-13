#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/RulerTicks.hpp>

#include <foundry/ui/scene/Painter.hpp>

#include <cmath>

namespace foundry::ui::scene
{
    static_assert(DrawingComponent<RulerTicks>, "RulerTicks must draw its node: NodeTree finds it by these member functions' names");

    void RulerTicks::Draw(Painter& painter, Point size) const
    {
        if (Spacing <= 0.f)
        {
            return;
        }
        const auto tick = [&](float y, float length)
        {
            if (y >= 0.f && y <= size.Y)
            {
                painter.Rectangle({ Leftward ? size.X - length : 0.f, y - Thickness / 2.f, length, Thickness }, Tint);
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
