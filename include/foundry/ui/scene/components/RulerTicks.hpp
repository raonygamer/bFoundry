#pragma once

#include <foundry/Export.hpp>
#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;

    // A ruler's ticks down its node's slot: a long one every Spacing from its top and a short
    // one halfway between, Thickness thick, standing out from the slot's left edge, or from
    // its right where Leftward. Offset moves them down, as a scrolling ruler's, by its
    // remainder in Spacing.
    struct FOUNDRY_API RulerTicks
    {
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };
        float Spacing = 20.f;
        float Long = 9.7f;
        float Short = 4.f;
        float Thickness = 1.f;
        bool Leftward = false;
        float Offset = 0.f;

        void draw(Painter& painter, Point size) const;
    };
}
