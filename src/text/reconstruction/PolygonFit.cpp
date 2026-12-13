#include <algorithm>
#include <cmath>
#include <foundry/text/reconstruction/ContourGeometry.hpp>
#include <foundry/text/reconstruction/PolygonFit.hpp>
#include <limits>

namespace foundry::text
{
    namespace
    {
        /// Recursively splits a span at its largest deviation from the chord.
        ///
        /// @param ring Sampled polyline with explicit end vertices.
        /// @param first Inclusive start index.
        /// @param last End index used as the chord endpoint.
        /// @param knots Receives start indices of accepted spans in order.
        void Simplify(const Ring& ring, size_t first, size_t last, std::vector<size_t>& knots)
        {
            const auto origin = ring[first], d = ring[last] - origin;
            const double squared = d.Dot(d);
            double worst = 0;
            size_t pivot = first;
            for (size_t i = first + 1; i < last; ++i)
            {
                auto offset = ring[i] - origin;
                double fraction = squared > 0 ? std::clamp(offset.Dot(d) / squared, 0., 1.) : 0.;
                auto residual = offset - d * fraction;
                double error = residual.Dot(residual);
                if (error > worst)
                {
                    worst = error;
                    pivot = i;
                }
            }
            if (worst > .65 * .65)
            {
                Simplify(ring, first, pivot, knots);
                Simplify(ring, pivot, last, knots);
            }
            else
                knots.push_back(first);
        }

        /// Infinite supporting line of a proposed polygon side.
        struct Line
        {
            PolygonVertex Origin, ///< Point on the supporting line.
                Along;            ///< Unit direction, zero for a collapsed chord.

            /// Fits a line to interior samples and snaps nearly axial directions.
            ///
            /// @param ring Boundary samples.
            /// @param first First sample index.
            /// @param last Last sample index, inclusive.
            /// @return Supporting line, falling back to the endpoint chord for sparse samples.
            static Line Fit(const Ring& ring, size_t first, size_t last)
            {
                PolygonVertex start = ring[first], end = ring[last], span = end - start;
                double length = span.GetLength();
                if (length < 1e-8)
                    return { start, {} };
                PolygonVertex d = span * (1. / length), sum = {};
                double xx = 0, xy = 0, yy = 0;
                int count = 0;
                for (size_t i = first; i <= last; ++i)
                {
                    auto v = ring[i] - start;
                    double t = v.Dot(d) / length;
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

            /// Intersects two supporting lines.
            ///
            /// @param other Adjacent supporting line.
            /// @return Intersection, or no value if the directions are too close to parallel.
            std::optional<PolygonVertex> Intersection(const Line& other) const
            {
                const double det = Along.Cross(other.Along);
                if (std::abs(det) < .06)
                    return {};
                return Origin + Along * ((other.Origin - Origin).Cross(other.Along) / det);
            }
        };

        /// Simplifies a traced loop and reconstructs corners from fitted lines.
        ///
        /// @param contour Contour to flatten and simplify.
        /// @return Candidate polygon, empty when no suitable boundary can be formed.
        Ring Polygon(const Contour& contour)
        {
            auto ring = ContourGeometry::Flatten(contour);
            if (ring.size() < 3 || ring.size() > 2048)
                return {};
            auto farthest = [&]()
            {
                auto origin = ring.front();
                return std::max_element(ring.begin(), ring.end(), [&](PolygonVertex a, PolygonVertex b)
                {
                    auto da = a - origin, db = b - origin;
                    return da.Dot(da) < db.Dot(db);
                });
            };
            auto start = farthest();
            std::rotate(ring.begin(), start, ring.end());
            auto split = std::size_t(farthest() - ring.begin());
            ring.push_back(ring.front());
            std::vector<size_t> knots;
            Simplify(ring, 0, split, knots);
            Simplify(ring, split, ring.size() - 1, knots);
            if (knots.size() < 3 || knots.size() > 64)
                return {};
            std::vector<Line> lines;
            for (size_t i = 0; i < knots.size(); ++i) lines.push_back(Line::Fit(ring, knots[i], i + 1 < knots.size() ? knots[i + 1] : ring.size() - 1));
            Ring result;
            for (size_t i = 0; i < knots.size(); ++i)
            {
                auto p = ring[knots[i]];
                auto corner = lines[(i + lines.size() - 1) % lines.size()].Intersection(lines[i]);
                result.push_back(corner && (*corner - p).GetLength() < 1.35 ? *corner : p);
            }
            return result;
        }

    }

    bool PolygonFit::Refine(Outline& outline, const BitmapFace& face, GlyphCell cell, PolygonCoverage::Error* residual)
    {
        // Keep the optional polygon search bounded for exceptionally large glyphs.
        if (cell.W > 64 || cell.H > 64 || outline.size() > 16)
            return false;
        Polygons paths;
        for (auto& contour : outline)
        {
            auto vertices = Polygon(contour);
            if (vertices.empty())
                return false;
            paths.push_back(std::move(vertices));
        }
        PolygonCoverage fit(face, cell);
        auto error = fit.Measure(paths);
        if (error.Cost > .004 * cell.W * cell.H || error.Peak > .52)
            return false;
        // Remove a short bevel only when the extrapolated sides explain the observed ink.
        for (auto& path : paths)
            for (size_t i = 0; i < path.size() && path.size() > 3;)
            {
                auto n = path.size(), j = (i + 1) % n;
                auto a = path[(i + n - 1) % n], b = path[i], c = path[j], d = path[(i + 2) % n];
                if ((b - c).GetLength() > 2.25)
                {
                    ++i;
                    continue;
                }
                auto left = b - a, right = c - d;
                auto dl = left.GetLength(), dr = right.GetLength();
                if (dl < .1 || dr < .1)
                {
                    ++i;
                    continue;
                }
                auto corner = Line{ a, left * (1 / dl) }.Intersection({ d, right * (1 / dr) });
                // Acute corners can lie several texels beyond a short bevel while
                // changing less than one texel of ink. Bound the extrapolation
                // by its measured sides and the area of the swept triangle.
                if (!corner || (*corner - b).GetLength() > dl || (*corner - c).GetLength() > dr || std::abs((c - b).Cross(*corner - b)) > 2.0)
                {
                    ++i;
                    continue;
                }
                auto original = path;
                path[i] = *corner;
                path.erase(path.begin() + j);
                auto proposal = fit.Measure(paths);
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
        for (double step : { .8, .4, .2, .1, .05, .025, .0125 })
        {
            for (int pass = 0; pass < 8; ++pass)
            {
                const auto before = error.Cost;
                for (auto& path : paths)
                    for (auto& v : path)
                        for (int axis = 0; axis < 2; ++axis)
                        {
                            auto& coordinate = axis ? v.Y : v.X;
                            double start = coordinate, best = start;
                            for (double offset : { -step, step })
                            {
                                coordinate = start + offset;
                                auto proposal = fit.Measure(paths);
                                if (proposal.Cost + 1.e-9 < error.Cost)
                                {
                                    error = proposal;
                                    best = coordinate;
                                }
                            }
                            coordinate = best;
                        }
                if (before - error.Cost < 1.e-8)
                    break;
            }
        }
        // Quantized edge pixels can give the two ends of an axis-aligned side
        // slightly different optimal coordinates. Test one shared coordinate.
        constexpr double AlphaStep = 1. / 15.;
        for (auto& ring : paths)
            for (std::size_t i = 0; i < ring.size(); ++i)
            {
                auto &a = ring[i], &b = ring[(i + 1) % ring.size()];
                const auto d = b - a;
                if (d.GetLength() < 1. || std::min(std::abs(d.X), std::abs(d.Y)) > 2 * AlphaStep)
                    continue;
                const bool vertical = std::abs(d.X) < std::abs(d.Y);
                auto &first = vertical ? a.X : a.Y, &last = vertical ? b.X : b.Y;
                const auto oldFirst = first, oldLast = last, mean = (first + last) * .5;
                first = last = mean;
                if (std::abs(mean - std::round(mean)) < AlphaStep * .5)
                    first = last = std::round(mean);
                const auto proposal = fit.Measure(paths);
                if (proposal.Cost <= error.Cost + .001 && proposal.Peak <= std::max(.075, error.Peak) && proposal.OpaqueErrors <= error.OpaqueErrors)
                    error = proposal;
                else
                {
                    first = oldFirst;
                    last = oldLast;
                }
            }
        if (error.Peak > .105)
        {
            if (error.Peak > 2 * AlphaStep)
                return false;
            // At an acute tip the sampled boundary has more freedom than its two
            // supporting lines. Charge the simpler model at most one BC2 alpha
            // step of squared error per fitted side.
            const auto hasAcuteTip = [](const Ring& path)
            {
                for (std::size_t i = 0; i < path.size(); ++i)
                {
                    const auto left = path[(i + path.size() - 1) % path.size()] - path[i], right = path[(i + 1) % path.size()] - path[i];
                    if (std::min(left.GetLength(), right.GetLength()) >= 3. && left.Dot(right) > .90 * left.GetLength() * right.GetLength())
                        return true;
                }
                return false;
            };
            if (!std::ranges::any_of(paths, hasAcuteTip))
                return false;
            Polygons traced;
            for (const auto& contour : outline) traced.push_back(ContourGeometry::Flatten(contour, .20));
            const auto original = fit.Measure(traced);
            std::size_t sides = 0, commands = 0;
            for (const auto& path : paths) sides += path.size();
            for (const auto& contour : outline) commands += contour.size();
            if (sides * 3 > commands || error.Cost > original.Cost + sides * AlphaStep * AlphaStep)
                return false;
        }
        if (error.Cost > .0008 * cell.W * cell.H || !ContourGeometry::PreservesTopology(paths, outline))
            return false;
        // Evaluate each boundary separately. A long straight outline can otherwise
        // hide the error from turning a round accent or counter into a polygon.
        for (std::size_t i = 0; i < paths.size(); ++i)
        {
            if (paths[i].size() < 5 || std::ranges::all_of(outline[i], &OutlinePoint::OnCurve))
                continue;
            auto fitted = std::move(paths[i]);
            paths[i] = ContourGeometry::Flatten(outline[i], .18);
            const auto traced = fit.Measure(paths);
            if (error.Cost > traced.Cost + fitted.size() * AlphaStep * AlphaStep)
                return false;
            paths[i] = std::move(fitted);
        }
        Outline result;
        for (auto& path : paths)
        {
            auto& contour = result.emplace_back();
            for (auto vertex : path) contour.push_back({ vertex.X, vertex.Y, true });
        }
        if (residual)
            *residual = error;
        outline = std::move(result);
        return true;
    }
}
