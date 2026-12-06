#pragma once
#include "Outline.hpp"
#include "PolygonCoverage.hpp"

namespace blackout::text
{
    class ContourGeometry
    {
    public:
        static void appendSpan(Ring& points, PolygonVertex start, PolygonVertex control, PolygonVertex end, bool curve, double spacing);
        static Ring flatten(const Contour& contour, double spacing = .25);
        static bool preservesTopology(const Polygons& paths, const Outline& original);
    };
}
