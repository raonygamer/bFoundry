#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    class FOUNDRY_API RoundedContour
    {
    public:
        struct Side
        {
            unsigned Direction = {};
            double Offset = {}, IncomingRadius = {}, OutgoingRadius = {};
        };

        static std::optional<RoundedContour> Detect(const Contour& contour);
        bool Render(Contour& contour, Ring& boundary) const;

        std::vector<Side>& GetSides()
        {
            return sides;
        }

    private:
        PolygonVertex Corner(std::size_t index) const;
        std::vector<Side> sides;
    };
}
