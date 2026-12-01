#include "PolygonFit.hpp"
#include "PolygonCoverage.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace fonts
{
    namespace
    {
        PolygonVertex asPoint(OutlinePoint p)
        {
            return { p.X, p.Y };
        }

        Ring flatten(const Contour& contour)
        {
            Ring points;
            auto a = asPoint(contour.front());
            for (size_t i = 1; i <= contour.size(); ++i)
            {
                const auto& command = contour[i % contour.size()];
                auto b = asPoint(command);
                const bool curve = !command.OnCurve;
                auto c = curve ? asPoint(contour[++i % contour.size()]) : b;
                double arc = (b - a).length() + (c - b).length();
                int count = std::max(1, int(std::ceil(arc * 4)));
                for (int j = 0; j < count; ++j)
                {
                    double t = double(j) / count, s = 1. - t;
                    auto p = curve ? a * (s * s) + b * (2 * s * t) + c * (t * t) : a * s + c * t;
                    if (points.empty() || (p - points.back()).length() > .015)
                        points.push_back(p);
                }
                a = c;
            }
            return points;
        }

        void simplify(const Ring& ring, size_t first, size_t last, std::vector<size_t>& knots)
        {
            const auto origin = ring[first], d = ring[last] - origin;
            const double squared = d.dot(d);
            double worst = 0;
            size_t pivot = first;
            for (size_t i = first + 1; i < last; ++i)
            {
                auto offset = ring[i] - origin;
                double fraction = squared > 0 ? std::clamp(offset.dot(d) / squared, 0., 1.) : 0.;
                auto residual = offset - d * fraction;
                double error = residual.dot(residual);
                if (error > worst)
                {
                    worst = error;
                    pivot = i;
                }
            }
            if (worst > .65 * .65)
            {
                simplify(ring, first, pivot, knots);
                simplify(ring, pivot, last, knots);
            }
            else
                knots.push_back(first);
        }

        struct Line
        {
            PolygonVertex Origin, Along;

            static Line fit(const Ring& ring, size_t first, size_t last)
            {
                PolygonVertex start = ring[first], end = ring[last], span = end - start;
                double length = span.length();
                if (length < 1e-8)
                    return { start, {} };
                PolygonVertex d = span * (1. / length), sum{};
                double xx = 0, xy = 0, yy = 0;
                int count = 0;
                for (size_t i = first; i <= last; ++i)
                {
                    auto v = ring[i] - start;
                    double t = v.dot(d) / length;
                    if (t < .15 || t > .85)
                        continue;
                    sum = sum + v;
                    xx += v.X * v.X;
                    yy += v.Y * v.Y;
                    xy += v.X * v.Y;
                    ++count;
                }
                PolygonVertex center = (start + end) * .5;
                if (count >= 3 && length > .9)
                {
                    auto mean = sum * (1. / count);
                    center = start + mean;
                    const double angle = .5 * std::atan2(2. * (xy - count * mean.X * mean.Y), xx - yy - count * (mean.X * mean.X - mean.Y * mean.Y));
                    d = { std::cos(angle), std::sin(angle) };
                }
                if (length >= 1.25 && std::min(std::abs(d.X), std::abs(d.Y)) * length < .16)
                    d = { std::round(d.X), std::round(d.Y) };
                return { center, d };
            }

            std::optional<PolygonVertex> intersection(const Line& other) const
            {
                const double det = Along.cross(other.Along);
                if (std::abs(det) < .06)
                    return {};
                return Origin + Along * ((other.Origin - Origin).cross(other.Along) / det);
            }
        };

        Ring polygon(const Contour& contour)
        {
            auto ring = flatten(contour);
            if (ring.size() < 3 || ring.size() > 2048)
                return {};
            auto farthest = [&]()
            {
                auto origin = ring.front();
                return std::max_element(ring.begin(), ring.end(), [&](PolygonVertex a, PolygonVertex b)
                {
                    auto da = a - origin, db = b - origin;
                    return da.dot(da) < db.dot(db);
                });
            };
            auto start = farthest();
            std::rotate(ring.begin(), start, ring.end());
            auto split = std::size_t(farthest() - ring.begin());
            ring.push_back(ring.front());
            std::vector<size_t> knots;
            simplify(ring, 0, split, knots);
            simplify(ring, split, ring.size() - 1, knots);
            if (knots.size() < 3 || knots.size() > 64)
                return {};
            std::vector<Line> lines;
            for (size_t i = 0; i < knots.size(); ++i) lines.push_back(Line::fit(ring, knots[i], i + 1 < knots.size() ? knots[i + 1] : ring.size() - 1));
            Ring result;
            for (size_t i = 0; i < knots.size(); ++i)
            {
                auto p = ring[knots[i]];
                auto corner = lines[(i + lines.size() - 1) % lines.size()].intersection(lines[i]);
                result.push_back(corner && (*corner - p).length() < 1.35 ? *corner : p);
            }
            return result;
        }

    }

    namespace
    {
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

        bool preservesTopology(const Polygons& paths, const Outline& original)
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

    bool PolygonFit::refine(Outline& outline, const BitmapFace& face, GlyphCell cell)
    {
        // Keep the optional polygon search bounded for exceptionally large glyphs.
        if (cell.W > 64 || cell.H > 64 || outline.size() > 16)
            return false;
        Polygons paths;
        for (auto& contour : outline)
        {
            auto vertices = polygon(contour);
            if (vertices.empty())
                return false;
            paths.push_back(std::move(vertices));
        }
        PolygonCoverage fit(face, cell);
        auto error = fit.measure(paths);
        if (error.Cost > .004 * cell.W * cell.H || error.Peak > .52)
            return false;
        // Remove a short bevel only when the extrapolated sides explain the observed ink.
        for (auto& path : paths)
            for (size_t i = 0; i < path.size() && path.size() > 3;)
            {
                auto n = path.size(), j = (i + 1) % n;
                auto a = path[(i + n - 1) % n], b = path[i], c = path[j], d = path[(i + 2) % n];
                if ((b - c).length() > 2.25)
                {
                    ++i;
                    continue;
                }
                auto left = b - a, right = c - d;
                auto dl = left.length(), dr = right.length();
                if (dl < .1 || dr < .1)
                {
                    ++i;
                    continue;
                }
                auto corner = Line{ a, left * (1 / dl) }.intersection({ d, right * (1 / dr) });
                // Acute corners can lie several texels beyond a short bevel while
                // changing less than one texel of ink. Bound the extrapolation
                // by its measured sides and the area of the swept triangle.
                if (!corner || (*corner - b).length() > dl || (*corner - c).length() > dr || std::abs((c - b).cross(*corner - b)) > 2.0)
                {
                    ++i;
                    continue;
                }
                auto original = path;
                path[i] = *corner;
                path.erase(path.begin() + j);
                auto proposal = fit.measure(paths);
                if (proposal.Cost <= error.Cost + .004 && proposal.Peak <= std::max(error.Peak, .09))
                {
                    error = proposal;
                    i = 0;
                }
                else
                {
                    path = std::move(original);
                    ++i;
                }
            }
        // Fit polygon vertices to the recorded areas with a bounded subpixel search.
        constexpr double offsets[]{ -.15, .15 };
        for (double scale : { 1., .5, .25 })
        {
            for (auto& path : paths)
                for (auto& v : path)
                    for (int axis = 0; axis < 2; ++axis)
                    {
                        auto& coordinate = axis ? v.Y : v.X;
                        double start = coordinate, best = start;
                        for (double offset : offsets)
                        {
                            coordinate = start + offset * scale;
                            auto proposal = fit.measure(paths);
                            if (proposal.Cost < error.Cost)
                            {
                                error = proposal;
                                best = coordinate;
                            }
                        }
                        coordinate = best;
                    }
        }
        if (error.Peak > .105 || error.Cost > .0008 * cell.W * cell.H || !preservesTopology(paths, outline))
            return false;
        Outline result;
        for (auto& path : paths)
        {
            auto& contour = result.emplace_back();
            for (auto vertex : path) contour.push_back({ vertex.X, vertex.Y, true });
        }
        outline = std::move(result);
        return true;
    }
}
