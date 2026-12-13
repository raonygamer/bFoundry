#include <algorithm>
#include <foundry/text/reconstruction/RoundedContour.hpp>
#include <foundry/text/reconstruction/RoundedFit.hpp>

namespace foundry::text
{
    namespace
    {
        /// Tries moving one side parameter in each direction and retains the best coverage.
        ///
        /// @param coordinate Offset or radius within the model.
        /// @param step Positive trial displacement in texels.
        /// @param radius True to exclude negative trial values.
        /// @param model Model containing the parameter.
        /// @param contour Rebuilt quadratic contour for the selected value.
        /// @param ring Rebuilt ring within the boundary collection.
        /// @param boundaries Complete set of rings including the one being adjusted.
        /// @param metric Reusable evaluator for glyph coverage.
        /// @param best Current error, updated on improvement.
        /// @return True if the parameter changed.
        bool FitCoordinate(double& coordinate, double step, bool radius, const RoundedContour& model, Contour& contour, Ring& ring, const Polygons& boundaries, PolygonCoverage& metric, PolygonCoverage::Error& best)
        {
            const double start = coordinate;
            double selected = start;
            for (const auto delta : { -step, step })
            {
                if (radius && start + delta < 0)
                    continue;
                coordinate = start + delta;
                if (model.Render(contour, ring))
                {
                    const auto error = metric.Measure(boundaries);
                    if (error.Cost + 1.e-8 < best.Cost)
                    {
                        best = error;
                        selected = coordinate;
                    }
                }
            }
            coordinate = selected;
            model.Render(contour, ring);
            return selected != start;
        }
    }

    bool RoundedFit::Refine(Outline& outline, const BitmapFace& face, GlyphCell cell)
    {
        if (cell.W > 32 || cell.H > 32 || outline.size() > 5)
            return false;
        std::vector<std::optional<RoundedContour>> models(outline.size());
        bool hasModel = false;
        for (std::size_t i = 0; i < outline.size(); ++i)
        {
            if (std::ranges::all_of(outline[i], &OutlinePoint::OnCurve))
                continue;
            models[i] = RoundedContour::Detect(outline[i]);
            if (!models[i])
                return false;
            hasModel = true;
        }
        if (!hasModel)
            return false;

        auto candidate = outline;
        Polygons boundaries;
        for (const auto& contour : outline)
            boundaries.push_back(ContourGeometry::Flatten(contour, .16));
        PolygonCoverage metric(face, cell);
        const auto original = metric.Measure(boundaries);
        for (std::size_t i = 0; i < models.size(); ++i)
            if (models[i] && !models[i]->Render(candidate[i], boundaries[i]))
                return false;
        auto best = metric.Measure(boundaries);
        if (best.Cost > .10 * cell.W * cell.H)
            return false;

        for (double step : { .45, .24, .12, .06, .03 })
            for (unsigned pass = 0; pass < 3; ++pass)
            {
                bool improved = false;
                for (std::size_t i = 0; i < models.size(); ++i)
                {
                    if (!models[i])
                        continue;
                    auto& model = *models[i];
                    for (auto& side : model.GetSides())
                    {
                        const auto fit = [&](double& value, bool radius)
                        {
                            return FitCoordinate(value, radius ? 2 * step : step, radius, model, candidate[i], boundaries[i], boundaries, metric, best);
                        };
                        improved |= fit(side.Offset, false);
                        improved |= fit(side.IncomingRadius, true);
                        improved |= fit(side.OutgoingRadius, true);
                    }
                }
                if (!improved)
                    break;
            }

        if (best.Cost < original.Cost && best.Peak <= std::min(.19, original.Peak) && best.OpaqueErrors <= original.OpaqueErrors &&
            best.Cost < .0015 * cell.W * cell.H && ContourGeometry::PreservesTopology(boundaries, outline))
        {
            outline = std::move(candidate);
            return true;
        }
        return false;
    }
}
