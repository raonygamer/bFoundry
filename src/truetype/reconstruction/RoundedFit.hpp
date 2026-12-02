#pragma once
#include "Outline.hpp"

namespace fonts
{
    class RoundedFit
    {
    public:
        static bool refine(Outline& outline, const BitmapFace& face, GlyphCell cell);
    };
}
