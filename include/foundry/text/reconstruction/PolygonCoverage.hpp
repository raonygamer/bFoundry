#pragma once

#include <cmath>
#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

namespace foundry::text
{
    struct FOUNDRY_API PolygonVertex
    {
        double X = {}, Y = {};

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

    class FOUNDRY_API PolygonCoverage
    {
    public:
        struct Error
        {
            double Cost = {}, Peak = {};
            unsigned OpaqueErrors = {};
        };

        PolygonCoverage(const BitmapFace& face, GlyphCell cell);
        Error measure(const Polygons& paths);
        Error setReference(const Polygons& paths);
        // Evaluate the signed area between the proposed span and the reference span.
        // Peak conservatively includes the unchanged reference maximum.
        Error measureChange(const Ring& change);

    private:
        struct Region
        {
            int Left, Top, Right, Bottom;
        };

        void accumulate(const Ring& ring, Region region);
        int m_Width, m_Height;
        std::vector<double> m_Target, m_Work, m_Reference;
        Error m_ReferenceError;
    };
}
