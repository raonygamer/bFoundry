#include <algorithm>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    namespace
    {
        /// Drops the outline command flag.
        ///
        /// @param p Endpoint or control point.
        /// @return Position in the glyph plane.
        PolygonVertex AsPoint(OutlinePoint p)
        {
            return { p.X, p.Y };
        }

        /// Tests containment using horizontal ray crossings.
        ///
        /// @param ring Polygon boundary.
        /// @param p Point to classify.
        /// @return True for odd crossing parity.
        bool Contains(const Ring& ring, PolygonVertex p)
        {
            bool inside = false;
            for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
            {
                auto a = ring[i], b = ring[j];
                if ((a.Y > p.Y) != (b.Y > p.Y) && p.X < (b.X - a.X) * (p.Y - a.Y) / (b.Y - a.Y) + a.X)
                    inside = !inside;
            }
            return inside;
        }

        /// Tests two closed segments for intersection.
        ///
        /// @param a First segment start.
        /// @param b First segment end.
        /// @param c Second segment start.
        /// @param d Second segment end.
        /// @return True for crossings, overlap or contact at an endpoint.
        bool Intersects(PolygonVertex a, PolygonVertex b, PolygonVertex c, PolygonVertex d)
        {
            if (std::max(a.X, b.X) < std::min(c.X, d.X) || std::max(c.X, d.X) < std::min(a.X, b.X) || std::max(a.Y, b.Y) < std::min(c.Y, d.Y) || std::max(c.Y, d.Y) < std::min(a.Y, b.Y))
                return false;
            auto s = b - a, t = d - c;
            return s.Cross(c - a) * s.Cross(d - a) <= 0 && t.Cross(a - c) * t.Cross(b - c) <= 0;
        }

    }

    void ContourGeometry::AppendSpan(Ring& points, PolygonVertex a, PolygonVertex b, PolygonVertex c, bool curve, double spacing)
    {
        double arc = (b - a).GetLength() + (c - b).GetLength();
        int count = std::max(1, int(std::ceil(arc / spacing)));
        for (int j = 0; j < count; ++j)
        {
            double t = double(j) / count, s = 1. - t;
            auto p = curve ? a * (s * s) + b * (2 * s * t) + c * (t * t) : a * s + c * t;
            if (points.empty() || (p - points.back()).GetLength() > .015)
                points.push_back(p);
        }
    }

    Ring ContourGeometry::Flatten(const Contour& contour, double spacing)
    {
        Ring points;
        auto a = AsPoint(contour.front());
        for (size_t i = 1; i <= contour.size(); ++i)
        {
            const auto& command = contour[i % contour.size()];
            auto b = AsPoint(command);
            const bool curve = !command.OnCurve;
            auto c = curve ? AsPoint(contour[++i % contour.size()]) : b;
            AppendSpan(points, a, b, c, curve, spacing);
            a = c;
        }
        return points;
    }

    bool ContourGeometry::PreservesTopology(const Polygons& paths, const Outline& original)
    {
        for (std::size_t i = 0; i < paths.size(); ++i)
        {
            auto& a = paths[i];
            for (std::size_t j = i; j < paths.size(); ++j)
            {
                auto& b = paths[j];
                for (std::size_t u = 0; u < a.size(); ++u)
                    for (std::size_t v = (i == j ? u + 1 : 0); v < b.size(); ++v)
                    {
                        if (i == j && (v == u + 1 || (u == 0 && v + 1 == a.size())))
                            continue;
                        if (Intersects(a[u], a[(u + 1) % a.size()], b[v], b[(v + 1) % b.size()]))
                            return false;
                    }
                if (i != j && (Contains(a, b.front()) != Contains(Flatten(original[i]), AsPoint(original[j].front())) ||
                               Contains(b, a.front()) != Contains(Flatten(original[j]), AsPoint(original[i].front()))))
                    return false;
            }
        }
        return true;
    }
}
