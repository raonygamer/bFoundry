#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Geometry.hpp>

namespace foundry::ui::scene
{
    class Painter;

    // Fills its node's slot with a colour.
    struct FOUNDRY_API Fill
    {
        Colour Tint = { 1.f, 1.f, 1.f, 1.f };

        void draw(Painter& painter, Point size) const;
    };
}
