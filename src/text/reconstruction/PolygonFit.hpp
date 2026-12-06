#pragma once
#include "Outline.hpp"
#include "PolygonCoverage.hpp"

namespace blackout::text
{
    class PolygonFit
    {
    public:
        static bool refine(Outline& outline, const BitmapFace& face, GlyphCell cell, PolygonCoverage::Error* residual = nullptr);
    };
}
