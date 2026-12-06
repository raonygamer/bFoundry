#pragma once
#include "ContourGeometry.hpp"

namespace foundry::text
{
    class BowlFit
    {
    public:
        static bool refine(Contour& contour, Polygons& paths, std::size_t index, PolygonCoverage& coverage, const Outline& original);
    };
}
