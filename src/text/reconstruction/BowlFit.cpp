#include <algorithm>
#include <array>
#include <foundry/text/reconstruction/BowlFit.hpp>
#include <foundry/text/reconstruction/RoundedContour.hpp>

namespace foundry::text
{
    namespace
    {
        /// Extents and corner radii of a candidate rounded bowl.
        struct Bounds
        {
            double Left,    ///< Minimum x in texels.
                Top,        ///< Minimum y in texels.
                Right,      ///< Maximum x in texels.
                Bottom;     ///< Maximum y in texels.
            double XRadius, ///< Horizontal corner radius.
                YRadius;    ///< Vertical corner radius.

            /// Constructs and samples a rounded rectangle in the original winding order.
            ///
            /// @param box Reusable side model overwritten for valid parameters.
            /// @param clockwise True for clockwise traversal in downward-positive coordinates.
            /// @param contour Receives the quadratic segments on success.
            /// @param path Receives the sampled boundary on success.
            /// @return False for invalid bounds, excessive radii or a degenerate rendered boundary.
            bool Render(RoundedContour& box, bool clockwise, Contour& contour, Ring& path) const
            {
                if (Left >= Right || Top >= Bottom || XRadius < 0 || YRadius < 0 || XRadius > (Right - Left) * .5 + .001 || YRadius > (Bottom - Top) * .5 + .001)
                    return false;
                box.GetSides().clear();
                std::array<double, 4> offsets = clockwise ? std::array{ Top, Right, Bottom, Left } : std::array{ Bottom, Right, Top, Left };
                for (unsigned i = 0; i < 4; ++i)
                {
                    const unsigned direction = clockwise ? i : (4 - i) % 4;
                    box.GetSides().push_back({ direction, offsets[i], direction % 2 ? XRadius : YRadius, direction % 2 ? YRadius : XRadius });
                }
                return box.Render(contour, path);
            }
        };
    }

    bool BowlFit::Refine(Contour& contour, Polygons& paths, std::size_t index, PolygonCoverage& coverage, const Outline& original)
    {
        auto& path = paths[index];
        if (path.size() < 3)
            return false;
        const auto [left, right] = std::ranges::minmax(path, {}, &PolygonVertex::X);
        const auto [top, bottom] = std::ranges::minmax(path, {}, &PolygonVertex::Y);
        const auto width = right.X - left.X, height = bottom.Y - top.Y;
        if (std::min(width, height) < 1.25)
            return false;
        double area = 0;
        for (std::size_t i = 0; i < path.size(); ++i) area += path[i].Cross(path[(i + 1) % path.size()]);
        if (std::abs(area) * .5 < width * height * .68)
            return false;
        const bool clockwise = area > 0;
        Bounds fit = { left.X, top.Y, right.X, bottom.Y, width * .26, height * .26 };
        const auto before = coverage.Measure(paths);
        auto backup = std::move(path);
        RoundedContour model;
        Contour candidate;
        fit.Render(model, clockwise, candidate, path);
        auto best = coverage.Measure(paths);
        if (best.Cost - before.Cost > .12 * (width + height))
        {
            path = std::move(backup);
            return false;
        }
        for (double step : { .48, .24, .12, .06, .03, .015 })
            for (int pass = 0; pass < 4; ++pass)
            {
                const double start = best.Cost;
                for (double* p : { &fit.Left, &fit.Top, &fit.Right, &fit.Bottom, &fit.XRadius, &fit.YRadius })
                {
                    const double base = *p;
                    double selected = base;
                    for (double sign : { -1., 1. })
                    {
                        *p = base + sign * step * ((p == &fit.XRadius || p == &fit.YRadius) ? 2. : 1.);
                        if (!fit.Render(model, clockwise, candidate, path))
                            continue;
                        const auto e = coverage.Measure(paths);
                        if (e.Cost + 1.e-9 < best.Cost)
                        {
                            best = e;
                            selected = *p;
                        }
                    }
                    *p = selected;
                }
                if (start - best.Cost < 1.e-8)
                    break;
            }
        fit.Render(model, clockwise, candidate, path);
        // Prefer matching corners when their coverage agrees to the precision of BC2.
        if ((best.Cost < before.Cost || (best.Cost <= before.Cost + .0005 * (width + height) && best.Peak <= .08)) && best.OpaqueErrors <= before.OpaqueErrors && best.Peak <= std::max(.085, before.Peak) && ContourGeometry::PreservesTopology(paths, original))
        {
            contour = std::move(candidate);
            return true;
        }
        path = std::move(backup);
        return false;
    }
}
