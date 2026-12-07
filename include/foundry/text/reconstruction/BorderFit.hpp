#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>

namespace foundry::text
{
    class FOUNDRY_API BorderFit
    {
    public:
        static void refine(Outline& outline, const BitmapFace& face, GlyphCell cell, bool fittedSides);
    };
}
