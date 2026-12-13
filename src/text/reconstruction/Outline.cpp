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
        constexpr int Density = 16; ///< Binary samples per source texel along each axis.
        constexpr int Margin = 1;   ///< Transparent border width in source texels around the trace.

        /// Position on a cubic curve during degree reduction.
        struct Point
        {
            double X, ///< Distance from the left of the cell.
                Y;    ///< Distance from the top of the cell.

            /// Bisects a segment for de Casteljau subdivision.
            ///
            /// @param b Other endpoint.
            /// @return Midpoint of the two positions.
            Point Middle(Point b) const
            {
                return { (X + b.X) * .5, (Y + b.Y) * .5 };
            }
        };

        /// Converts a point from the supersampled and padded trace.
        ///
        /// @param p Point returned by Potrace.
        /// @return Position relative to the glyph origin in source texels.
        Point ToPoint(potrace_dpoint_t p)
        {
            return { p.x / Density - Margin, p.y / Density - Margin };
        }

        /// Appends quadratic approximations of a cubic Bézier, subdividing until the error bound or depth limit
        /// is reached.
        ///
        /// @param contour Contour already ending at the start point.
        /// @param a Cubic start.
        /// @param b Control adjacent to the start.
        /// @param c Control adjacent to the end.
        /// @param d Cubic end.
        /// @param depth Current subdivision depth, initially zero.
        void Quadratic(Contour& contour, Point a, Point b, Point c, Point d, int depth)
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
            auto ab = a.Middle(b), bc = b.Middle(c), cd = c.Middle(d);
            auto lo = ab.Middle(bc), hi = bc.Middle(cd), mid = lo.Middle(hi);
            Quadratic(contour, a, ab, lo, mid, depth + 1);
            Quadratic(contour, mid, hi, cd, d, depth + 1);
        }
    }

    std::optional<Outline> OutlineTracer::Trace(const BitmapFace& face, GlyphCell cell)
    {
        if (cell.X < 0 || cell.Y < 0 || cell.W <= 0 || cell.H <= 0 ||
            cell.W > 256 || cell.H > 256 || cell.X > face.Width - cell.W || cell.Y > face.Height - cell.H ||
            face.Pixels.size() != std::size_t(face.Width) * face.Height)
            return {};
        const auto width = (cell.W + 2 * Margin) * Density, height = (cell.H + 2 * Margin) * Density;
        constexpr int Bits = std::numeric_limits<potrace_word>::digits;
        const int stride = (width + Bits - 1) / Bits;
        GlyphGeometry geometry(face, cell);
        std::vector<potrace_word> words(stride * height);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                if (geometry.Contains((x + .5) / Density - Margin - .5, (y + .5) / Density - Margin - .5))
                    words[y * stride + x / Bits] |= static_cast<potrace_word>(1) << (Bits - 1 - x % Bits);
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
            auto last = ToPoint(curve.c[curve.n - 1][2]);
            contour.push_back({ last.X, last.Y, true });
            for (int i = 0; i < curve.n; ++i)
            {
                auto end = ToPoint(curve.c[i][2]);
                if (curve.tag[i] == POTRACE_CORNER)
                {
                    auto corner = ToPoint(curve.c[i][1]);
                    contour.push_back({ corner.X, corner.Y, true });
                    contour.push_back({ end.X, end.Y, true });
                }
                else
                    Quadratic(contour, last, ToPoint(curve.c[i][0]), ToPoint(curve.c[i][1]), end, 0);
                last = end;
            }
            contour.pop_back();
        }
        auto polygon = outline;
        PolygonCoverage::Error polygonError = {};
        const bool hasPolygon = PolygonFit::Refine(polygon, face, cell, &polygonError);
        constexpr double AlphaStep = 1. / 15.;
        if (hasPolygon && polygonError.Peak <= AlphaStep)
            return polygon;
        GlyphRegions::Refine(outline, face, cell);
        const bool fittedSides = RoundedFit::Refine(outline, face, cell);
        BorderFit::Refine(outline, face, cell, fittedSides);
        if (hasPolygon)
        {
            Polygons paths;
            for (const auto& contour : outline) paths.push_back(ContourGeometry::Flatten(contour, .12));
            const auto curveError = PolygonCoverage(face, cell).Measure(paths);
            if (curveError.Cost + AlphaStep * AlphaStep >= polygonError.Cost || curveError.Peak >= polygonError.Peak)
                return polygon;
        }
        return outline;
    }
}
