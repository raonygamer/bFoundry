#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    class FOUNDRY_API BowlFit
    {
    public:
        static bool refine(Contour& contour, Polygons& paths, std::size_t index, PolygonCoverage& coverage, const Outline& original);
    };
}
