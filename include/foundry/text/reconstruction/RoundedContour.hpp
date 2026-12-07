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

        static std::optional<RoundedContour> detect(const Contour& contour);
        bool render(Contour& contour, Ring& boundary) const;

        std::vector<Side>& sides()
        {
            return m_Sides;
        }

    private:
        PolygonVertex corner(std::size_t index) const;
        std::vector<Side> m_Sides;
    };
}
