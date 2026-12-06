#pragma once
#include "Outline.hpp"

namespace blackout::text
{
    class RoundedFit
    {
    public:
        static bool refine(Outline& outline, const BitmapFace& face, GlyphCell cell);
    };
}
