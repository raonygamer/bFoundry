#pragma once
#include "Outline.hpp"
#include "PolygonCoverage.hpp"

namespace fonts
{
    class ContourGeometry
    {
    public:
        static Ring flatten(const Contour& contour, double spacing = .25);
        static bool preservesTopology(const Polygons& paths, const Outline& original);
    };
}
