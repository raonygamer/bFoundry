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

        double Dot(PolygonVertex b) const
        {
            return X * b.X + Y * b.Y;
        }

        double Cross(PolygonVertex b) const
        {
            return X * b.Y - Y * b.X;
        }

        double GetLength() const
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
        Error Measure(const Polygons& paths);
        Error SetReference(const Polygons& paths);
        // Evaluate the signed area between the proposed span and the reference span.
        // Peak conservatively includes the unchanged reference maximum.
        Error MeasureChange(const Ring& change);

    private:
        struct Region
        {
            int Left, Top, Right, Bottom;
        };

        void Accumulate(const Ring& ring, Region region);
        int width, height;
        std::vector<double> target, work, reference;
        Error referenceError;
    };
}
