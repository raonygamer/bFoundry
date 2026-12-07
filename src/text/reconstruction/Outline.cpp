#include <algorithm>
#include <cmath>
#include <foundry/text/reconstruction/BorderFit.hpp>
#include <foundry/text/reconstruction/ContourGeometry.hpp>
#include <foundry/text/reconstruction/GlyphGeometry.hpp>
#include <foundry/text/reconstruction/GlyphRegions.hpp>
#include <foundry/text/reconstruction/Outline.hpp>
#include <foundry/text/reconstruction/PolygonFit.hpp>
#include <foundry/text/reconstruction/RoundedFit.hpp>
#include <limits>
#include <memory>
#include <potracelib.h>

namespace foundry::text
{
    namespace
    {
        constexpr int Density = 16;
        constexpr int Margin = 1;

        struct Point
        {
            double X, Y;

            Point middle(Point b) const
            {
                return { (X + b.X) * .5, (Y + b.Y) * .5 };
            }
        };

        Point point(potrace_dpoint_t p)
        {
            return { p.x / Density - Margin, p.y / Density - Margin };
        }

        void quadratic(Contour& contour, Point a, Point b, Point c, Point d, int depth)
        {
            // Degree reduction with a subpixel error bound in source texels.
            const Point q = { (3 * (b.X + c.X) - a.X - d.X) * .25, (3 * (b.Y + c.Y) - a.Y - d.Y) * .25 };
            const auto error = std::hypot(d.X - 3 * c.X + 3 * b.X - a.X, d.Y - 3 * c.Y + 3 * b.Y - a.Y);
            if (error <= .8 || depth == 8)
            {
                contour.push_back({ q.X, q.Y, false });
                contour.push_back({ d.X, d.Y, true });
                return;
            }
            auto ab = a.middle(b), bc = b.middle(c), cd = c.middle(d);
            auto lo = ab.middle(bc), hi = bc.middle(cd), mid = lo.middle(hi);
            quadratic(contour, a, ab, lo, mid, depth + 1);
            quadratic(contour, mid, hi, cd, d, depth + 1);
        }
    }

    std::optional<Outline> OutlineTracer::trace(const BitmapFace& face, GlyphCell cell)
    {
        if (cell.X < 0 || cell.Y < 0 || cell.W <= 0 || cell.H <= 0 ||
            cell.W > 256 || cell.H > 256 || cell.X > face.Width - cell.W || cell.Y > face.Height - cell.H ||
            face.Pixels.size() != std::size_t(face.Width) * face.Height)
            return {};
        const auto width = (cell.W + 2 * Margin) * Density, height = (cell.H + 2 * Margin) * Density;
        constexpr int bits = std::numeric_limits<potrace_word>::digits;
        const int stride = (width + bits - 1) / bits;
        GlyphGeometry geometry(face, cell);
        std::vector<potrace_word> words(stride * height);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                if (geometry.contains((x + .5) / Density - Margin - .5, (y + .5) / Density - Margin - .5))
                    words[y * stride + x / bits] |= static_cast<potrace_word>(1) << (bits - 1 - x % bits);
        potrace_bitmap_t bitmap = { width, height, stride, words.data() };
        std::unique_ptr<potrace_param_t, decltype(&potrace_param_free)> params(potrace_param_default(), potrace_param_free);
        if (!params)
            return {};
        // Discard isolated contours smaller than one quarter of a source texel.
        params->turdsize = Density * Density / 4;
        params->alphamax = .60;
        params->opttolerance = .05 * Density;
        std::unique_ptr<potrace_state_t, decltype(&potrace_state_free)> result(potrace_trace(params.get(), &bitmap), potrace_state_free);
        if (!result || result->status != POTRACE_STATUS_OK || !result->plist)
            return {};
        Outline outline;
        for (auto* path = result->plist; path; path = path->next)
        {
            const auto& curve = path->curve;
            if (curve.n <= 0)
                return {};
            auto& contour = outline.emplace_back();
            auto last = point(curve.c[curve.n - 1][2]);
            contour.push_back({ last.X, last.Y, true });
            for (int i = 0; i < curve.n; ++i)
            {
                auto end = point(curve.c[i][2]);
                if (curve.tag[i] == POTRACE_CORNER)
                {
                    auto corner = point(curve.c[i][1]);
                    contour.push_back({ corner.X, corner.Y, true });
                    contour.push_back({ end.X, end.Y, true });
                }
                else
                    quadratic(contour, last, point(curve.c[i][0]), point(curve.c[i][1]), end, 0);
                last = end;
            }
            contour.pop_back();
        }
        auto polygon = outline;
        PolygonCoverage::Error polygonError = {};
        const bool hasPolygon = PolygonFit::refine(polygon, face, cell, &polygonError);
        constexpr double alphaStep = 1. / 15.;
        if (hasPolygon && polygonError.Peak <= alphaStep)
            return polygon;
        GlyphRegions::refine(outline, face, cell);
        const bool fittedSides = RoundedFit::refine(outline, face, cell);
        BorderFit::refine(outline, face, cell, fittedSides);
        if (hasPolygon)
        {
            Polygons paths;
            for (const auto& contour : outline) paths.push_back(ContourGeometry::flatten(contour, .12));
            const auto curveError = PolygonCoverage(face, cell).measure(paths);
            if (curveError.Cost + alphaStep * alphaStep >= polygonError.Cost || curveError.Peak >= polygonError.Peak)
                return polygon;
        }
        return outline;
    }
}
