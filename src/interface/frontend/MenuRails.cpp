#include "MenuRails.hpp"
#include <blackout/FlashClip.hpp>
#include <cmath>

namespace presentation
{
    // The two stock side panels share the same rail artwork across the front end.
    // Its broad vertical stroke is at depth 9, or inside depth 7 on the mirrored panel.
    void MenuRails::place(const blackout::MenuFrame& frame)
    {
        using namespace blackout::movie;
        ClipHandle main(frame.Main);
        ClipHandle bar(frame.member(frame.Main, "ButtonSelector"));
        if (!blackout::movie::character(bar) || bar->Data->Frame != 9)
            return;
        for (bool left : { true, false })
        {
            auto arm = childAtDepth(bar, left ? 3 : 5);
            auto tick = childAtDepth(bar, left ? 9 : 7);
            float line[4];
            if (!arm || !tick || !frame.stageBounds(arm.address(), line) || line[2] - line[0] < 5.f)
                continue;
            float outer = line[left ? 0 : 2], inner = line[left ? 2 : 0];
            for (auto panel = firstChild(main); panel; panel = panel->Next)
            {
                if (clipType(panel) != SpriteType || named(panel))
                    continue;
                for (auto stroke : { childAtDepth(panel, 9), childAtDepth(childAtDepth(panel, 7), 1) })
                {
                    float rail[4];
                    if (!stroke || !frame.stageBounds(stroke.address(), rail))
                        continue;
                    float width = rail[2] - rail[0];
                    if (width < 3 || width > 8 || rail[3] - rail[1] < 400 || line[1] < rail[1] || line[3] > rail[3])
                        continue;
                    float edge = rail[left ? 2 : 0];
                    // Only correct a junction authored at this stroke. Long arms can run offscreen.
                    if (std::abs(edge - outer) > width || std::abs(edge - outer) < 0.025f)
                        continue;
                    float factor = (edge - inner) / (outer - inner);
                    float pivot = tick->Transform.X;
                    float& x = arm->Transform.X;
                    x = pivot + (x - pivot) * factor;
                    arm->Transform.A *= factor;
                    break;
                }
            }
        }
    }

}
