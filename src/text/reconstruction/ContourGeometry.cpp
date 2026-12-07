#include <algorithm>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    namespace
    {
        PolygonVertex asPoint(OutlinePoint p)
        {
            return { p.X, p.Y };
        }

        bool contains(const Ring& ring, PolygonVertex p)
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

        bool intersects(PolygonVertex a, PolygonVertex b, PolygonVertex c, PolygonVertex d)
        {
            if (std::max(a.X, b.X) < std::min(c.X, d.X) || std::max(c.X, d.X) < std::min(a.X, b.X) || std::max(a.Y, b.Y) < std::min(c.Y, d.Y) || std::max(c.Y, d.Y) < std::min(a.Y, b.Y))
                return false;
            auto s = b - a, t = d - c;
            return s.cross(c - a) * s.cross(d - a) <= 0 && t.cross(a - c) * t.cross(b - c) <= 0;
        }

    }

    void ContourGeometry::appendSpan(Ring& points, PolygonVertex a, PolygonVertex b, PolygonVertex c, bool curve, double spacing)
    {
        double arc = (b - a).length() + (c - b).length();
        int count = std::max(1, int(std::ceil(arc / spacing)));
        for (int j = 0; j < count; ++j)
        {
            double t = double(j) / count, s = 1. - t;
            auto p = curve ? a * (s * s) + b * (2 * s * t) + c * (t * t) : a * s + c * t;
            if (points.empty() || (p - points.back()).length() > .015)
                points.push_back(p);
        }
    }

    Ring ContourGeometry::flatten(const Contour& contour, double spacing)
    {
        Ring points;
        auto a = asPoint(contour.front());
        for (size_t i = 1; i <= contour.size(); ++i)
        {
            const auto& command = contour[i % contour.size()];
            auto b = asPoint(command);
            const bool curve = !command.OnCurve;
            auto c = curve ? asPoint(contour[++i % contour.size()]) : b;
            appendSpan(points, a, b, c, curve, spacing);
            a = c;
        }
        return points;
    }

    bool ContourGeometry::preservesTopology(const Polygons& paths, const Outline& original)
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
                        if (intersects(a[u], a[(u + 1) % a.size()], b[v], b[(v + 1) % b.size()]))
                            return false;
                    }
                if (i != j && (contains(a, b.front()) != contains(flatten(original[i]), asPoint(original[j].front())) ||
                               contains(b, a.front()) != contains(flatten(original[j]), asPoint(original[i].front()))))
                    return false;
            }
        }
        return true;
    }
}
