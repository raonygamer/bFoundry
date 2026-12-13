#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>

namespace foundry::text
{
    class FOUNDRY_API GlyphRegions
    {
    public:
        static void Refine(Outline& outline, const BitmapFace& face, GlyphCell cell);

    private:
        static std::vector<GlyphCell> Separate(const BitmapFace& face, GlyphCell cell);
    };
}
