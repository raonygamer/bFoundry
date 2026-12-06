#pragma once
#include "ContourGeometry.hpp"

namespace blackout::text
{
    class RoundedContour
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
