#include <algorithm>
#include <foundry/text/reconstruction/RoundedContour.hpp>
#include <foundry/text/reconstruction/RoundedFit.hpp>

namespace foundry::text
{
    namespace
    {
        bool fitCoordinate(double& coordinate, double step, bool radius, const RoundedContour& model, Contour& contour, Ring& ring, const Polygons& boundaries, PolygonCoverage& metric, PolygonCoverage::Error& best)
        {
            const double start = coordinate;
            double selected = start;
            for (const auto delta : { -step, step })
            {
                if (radius && start + delta < 0)
                    continue;
                coordinate = start + delta;
                if (model.render(contour, ring))
                {
                    const auto error = metric.measure(boundaries);
                    if (error.Cost + 1.e-8 < best.Cost)
                    {
                        best = error;
                        selected = coordinate;
                    }
                }
            }
            coordinate = selected;
            model.render(contour, ring);
            return selected != start;
        }
    }

    bool RoundedFit::refine(Outline& outline, const BitmapFace& face, GlyphCell cell)
    {
        if (cell.W > 32 || cell.H > 32 || outline.size() > 5)
            return false;
        std::vector<std::optional<RoundedContour>> models(outline.size());
        bool hasModel = false;
        for (std::size_t i = 0; i < outline.size(); ++i)
        {
            if (std::ranges::all_of(outline[i], &OutlinePoint::OnCurve))
                continue;
            models[i] = RoundedContour::detect(outline[i]);
            if (!models[i])
                return false;
            hasModel = true;
        }
        if (!hasModel)
            return false;

        auto candidate = outline;
        Polygons boundaries;
        for (const auto& contour : outline)
            boundaries.push_back(ContourGeometry::flatten(contour, .16));
        PolygonCoverage metric(face, cell);
        const auto original = metric.measure(boundaries);
        for (std::size_t i = 0; i < models.size(); ++i)
            if (models[i] && !models[i]->render(candidate[i], boundaries[i]))
                return false;
        auto best = metric.measure(boundaries);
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
                    for (auto& side : model.sides())
                    {
                        const auto fit = [&](double& value, bool radius)
                        {
                            return fitCoordinate(value, radius ? 2 * step : step, radius, model, candidate[i], boundaries[i], boundaries, metric, best);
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
            best.Cost < .0015 * cell.W * cell.H && ContourGeometry::preservesTopology(boundaries, outline))
        {
            outline = std::move(candidate);
            return true;
        }
        return false;
    }
}
