#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>
#include <foundry/text/reconstruction/PolygonCoverage.hpp>

namespace foundry::text
{
    class FOUNDRY_API ContourGeometry
    {
    public:
        static void appendSpan(Ring& points, PolygonVertex start, PolygonVertex control, PolygonVertex end, bool curve, double spacing);
        static Ring flatten(const Contour& contour, double spacing = .25);
        static bool preservesTopology(const Polygons& paths, const Outline& original);
    };
}
