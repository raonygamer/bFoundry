#pragma once
#include "Outline.hpp"

namespace foundry::text
{
    class RoundedFit
    {
    public:
        static bool refine(Outline& outline, const BitmapFace& face, GlyphCell cell);
    };
}
