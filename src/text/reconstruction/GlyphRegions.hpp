#pragma once
#include "Outline.hpp"

namespace blackout::text
{
    class GlyphRegions
    {
    public:
        static void refine(Outline& outline, const BitmapFace& face, GlyphCell cell);

    private:
        static std::vector<GlyphCell> separate(const BitmapFace& face, GlyphCell cell);
    };
}
