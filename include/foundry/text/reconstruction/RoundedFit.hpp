#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>

namespace foundry::text
{
    class FOUNDRY_API RoundedFit
    {
    public:
        static bool refine(Outline& outline, const BitmapFace& face, GlyphCell cell);
    };
}
