#pragma once
#include "BitmapFace.hpp"
#include <cmath>

namespace fonts
{
    struct PolygonVertex
    {
        double X{}, Y{};

        PolygonVertex operator+(PolygonVertex b) const
        {
            return { X + b.X, Y + b.Y };
        }

        PolygonVertex operator-(PolygonVertex b) const
        {
            return { X - b.X, Y - b.Y };
        }

        PolygonVertex operator*(double s) const
        {
            return { X * s, Y * s };
        }

        double dot(PolygonVertex b) const
        {
            return X * b.X + Y * b.Y;
        }

        double cross(PolygonVertex b) const
        {
            return X * b.Y - Y * b.X;
        }

        double length() const
        {
            return std::hypot(X, Y);
        }
    };

    using Ring = std::vector<PolygonVertex>;
    using Polygons = std::vector<Ring>;

    class PolygonCoverage
    {
    public:
        struct Error
        {
            double Cost{}, Peak{};
            unsigned OpaqueErrors{};
        };

        PolygonCoverage(const BitmapFace& face, GlyphCell cell);
        Error measure(const Polygons& paths);

    private:
        int m_Width, m_Height;
        std::vector<double> m_Target, m_Work;
    };
}
