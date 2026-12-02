#pragma once
#include <blackout/FlashClip.hpp>
#include <blackout/MenuFrame.hpp>
#include <cmath>

namespace blackout
{
    // Fit the retail selector's rectangle in its own stage-aligned coordinate system.
    // Bounds include the shape's origin and authored transform on the current movie frame.
    class SelectionBox
    {
    public:
        static void fit(const MenuFrame& frame, movie::ClipHandle selector, float left, float width)
        {
            for (auto part = movie::firstChild(selector); part; part = part->Next)
            {
                if (movie::depth(part) != 1)
                {
                    movie::showClip(part, false);
                    continue;
                }
                auto& transform = part->Transform;
                const auto b = frame.parentBounds(part.address());
                const float extent = b.Right - b.Left;
                if (extent <= 0.f || !std::isfinite(extent))
                    continue;
                const float scale = width / extent;
                transform.A *= scale;
                transform.X = left + (transform.X - b.Left) * scale;
            }
        }
    };
}
