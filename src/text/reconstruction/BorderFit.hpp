#pragma once
#include "Outline.hpp"

namespace foundry::text
{
    class BorderFit
    {
    public:
        static void refine(Outline& outline, const BitmapFace& face, GlyphCell cell, bool fittedSides);
    };
}
