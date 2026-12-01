#pragma once
#include "Outline.hpp"

namespace fonts
{
    class PolygonFit
    {
    public:
        static void refine(Outline& outline, const BitmapFace& face, GlyphCell cell);
    };
}
