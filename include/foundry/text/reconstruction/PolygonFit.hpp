#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>
#include <foundry/text/reconstruction/PolygonCoverage.hpp>

namespace foundry::text
{
    class FOUNDRY_API PolygonFit
    {
    public:
        static bool Refine(Outline& outline, const BitmapFace& face, GlyphCell cell, PolygonCoverage::Error* residual = nullptr);
    };
}
