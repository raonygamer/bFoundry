#include <algorithm>
#include <foundry/text/reconstruction/BorderFit.hpp>
#include <foundry/text/reconstruction/BowlFit.hpp>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    namespace
    {
        /// Two-dimensional position or displacement on the sampled boundary.
        using Point = PolygonVertex;
        constexpr double Spacing = .18; ///< Target distance in texels between samples of a fitted span.

        /// One segment whose end is the start of the next segment in the loop.
        struct Span
        {
            Point Start, ///< On-curve start of the span.
                Control; ///< Bézier control for curved spans.
            bool Curved; ///< True for a quadratic span, false for a line.
        };

        /// Groups a contour into spans, associating each control with its preceding endpoint.
        ///
        /// @param contour Closed loop beginning with an on-curve point.
        /// @return Spans in traversal order.
        std::vector<Span> Segments(const Contour& contour)
        {
            std::vector<Span> result;
            for (std::size_t i = 0; i < contour.size(); ++i)
            {
                auto a = contour[i];
                auto b = contour[(i + 1) % contour.size()];
                result.push_back({ { a.X, a.Y }, { b.X, b.Y }, !b.OnCurve });
                if (!b.OnCurve)
                    ++i;
            }
            return result;
        }

        /// Expands span records into alternating commands where curves need controls.
        ///
        /// @param spans Segments in cyclic order.
        /// @return Contour with implicit closure.
        Contour MakeContour(const std::vector<Span>& spans)
        {
            Contour contour;
            for (auto& span : spans)
            {
                contour.push_back({ span.Start.X, span.Start.Y, true });
                if (span.Curved)
                    contour.push_back({ span.Control.X, span.Control.Y, false });
            }
            return contour;
        }

        /// A proposed replacement for a contiguous run of spans.
        struct Fit
        {
            double Score = {};      ///< Improvement score taking both coverage and simplification into account.
            std::size_t First = {}, ///< First span index.
                Count = {};         ///< Number of spans replaced.
            Span NewSpan;           ///< Single span to substitute for the run.
        };

        /// Samples of a cyclic span range including both ends.
        struct Run
        {
            Ring Samples;                 ///< Sample positions in traversal order.
            std::vector<double> Distance; ///< Cumulative polyline lengths measured from the first sample.

            /// Samples consecutive spans and accumulates distances for curve fitting.
            ///
            /// @param spans Nonempty closed boundary.
            /// @param first Index at which sampling starts.
            /// @param count Number of spans to sample, wrapping around the boundary.
            Run(const std::vector<Span>& spans, std::size_t first, std::size_t count)
            {
                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto& s = spans[(first + i) % spans.size()];
                    auto a = s.Start, b = s.Control, c = spans[(first + i + 1) % spans.size()].Start;
                    ContourGeometry::AppendSpan(Samples, a, s.Curved ? b : c, c, s.Curved, Spacing);
                }
                Samples.push_back(spans[(first + count) % spans.size()].Start);
                Distance.push_back(0);
                for (std::size_t i = 1; i < Samples.size(); ++i) Distance.push_back(Distance.back() + (Samples[i] - Samples[i - 1]).GetLength());
            }

            /// Fits a chord or a least-squares quadratic through the run endpoints.
            ///
            /// @param curved True to solve for a quadratic control.
            /// @return Replacement, or no value for a degenerate or poorly fitting run.
            std::optional<Span> Fit(bool curved) const
            {
                const auto a = Samples.front(), b = Samples.back(), chord = b - a;
                const auto squared = chord.Dot(chord), length = Distance.back();
                if (squared < .04 || std::sqrt(squared) < .45 * length)
                    return {};
                Point ctrl = {};
                if (curved)
                {
                    double sum = 0;
                    for (std::size_t i = 1; i + 1 < Samples.size(); ++i)
                    {
                        const double t = Distance[i] / length, s = 1 - t, weight = 2 * s * t;
                        ctrl = ctrl + (Samples[i] - a * (s * s) - b * (t * t)) * weight;
                        sum += weight * weight;
                    }
                    if (sum < .001)
                        return {};
                    ctrl = ctrl * (1 / sum);
                    if ((ctrl - a).Dot(chord) < 0 || (ctrl - b).Dot(chord) > 0)
                        return {};
                }
                for (std::size_t i = 1; i + 1 < Samples.size(); ++i)
                {
                    const double t = curved ? Distance[i] / length : std::clamp((Samples[i] - a).Dot(chord) / squared, 0., 1.);
                    const double s = 1. - t;
                    auto predicted = curved ? a * (s * s) + ctrl * (2 * s * t) + b * (t * t) : a + chord * t;
                    if ((Samples[i] - predicted).GetLength() > .62)
                        return {};
                }
                return Span{ a, ctrl, curved };
            }
        };

        /// Rotates the selected run to the front and replaces it with one span.
        ///
        /// @param spans Cyclic segments modified in place.
        /// @param first Index of the first selected span.
        /// @param count Positive number of spans to remove.
        /// @param replacement Span joining the two run endpoints.
        void Merge(std::vector<Span>& spans, std::size_t first, std::size_t count, Span replacement)
        {
            std::rotate(spans.begin(), spans.begin() + first, spans.end());
            spans.erase(spans.begin() + 1, spans.begin() + count);
            spans.front() = replacement;
        }

        /// Repeatedly merges runs that pass whole-glyph error and topology checks.
        ///
        /// @param contour Working contour, updated after each verified replacement.
        /// @param paths Oriented boundaries, updated at the specified index for each accepted fit.
        /// @param index Position of the contour in both the working paths and the original outline.
        /// @param metric Reusable evaluator for the whole glyph.
        /// @param original Traced outline used to check contour nesting.
        void FitRuns(Contour& contour, Polygons& paths, std::size_t index, PolygonCoverage& metric, const Outline& original)
        {
            auto spans = Segments(contour);
            // All distances and error bounds are measured in original atlas texels.
            if (spans.size() > 96 || spans.size() < 4)
                return;
            const auto initial = metric.Measure(paths);
            for (std::size_t pass = 0; pass < 24; ++pass)
            {
                const auto current = metric.SetReference(paths);
                Fit best;
                for (std::size_t i = 0; i < spans.size(); ++i)
                    for (std::size_t n = 1; n <= std::min<std::size_t>(9, spans.size() - 2); ++n)
                    {
                        // Crossing the first command is valid in a closed contour.
                        if (n == 1 && !spans[i].Curved)
                            continue;
                        const Run run(spans, i, n);
                        for (bool curve : { false, true })
                        {
                            if (n == 1 && curve)
                                continue;
                            auto candidate = run.Fit(curve);
                            if (!candidate)
                                continue;
                            Ring change(run.Samples.rbegin(), run.Samples.rend());
                            if (curve)
                            {
                                auto a = run.Samples.front(), b = candidate->Control, c = run.Samples.back();
                                ContourGeometry::AppendSpan(change, a, b, c, true, Spacing);
                            }
                            const auto e = metric.MeasureChange(change);
                            if (e.Peak > std::max(.09, initial.Peak + .002) || e.OpaqueErrors > initial.OpaqueErrors || e.Cost > initial.Cost + .002 || e.Cost > current.Cost + .0015)
                                continue;
                            const double gain = current.Cost - e.Cost + .0015 * (n - 1) + (curve ? 0 : .0015);
                            if (gain > best.Score)
                                best = { gain, i, n, *candidate };
                        }
                    }
                if (!best.Count)
                    break;
                Merge(spans, best.First, best.Count, best.NewSpan);
                auto candidate = MakeContour(spans);
                auto saved = std::move(paths[index]);
                paths[index] = ContourGeometry::Flatten(candidate, Spacing);
                const auto verified = metric.Measure(paths);
                if (verified.Cost > initial.Cost + .002 || verified.Peak > std::max(.09, initial.Peak + .002) ||
                    verified.OpaqueErrors > initial.OpaqueErrors || !ContourGeometry::PreservesTopology(paths, original))
                {
                    paths[index] = std::move(saved);
                    break;
                }
                contour = std::move(candidate);
            }
        }
    }

    void BorderFit::Refine(Outline& outline, const BitmapFace& face, GlyphCell cell, bool fittedSides)
    {
        if (cell.W > 32 || cell.H > 32 || outline.size() > 6)
            return;
        auto candidate = outline;
        Polygons paths;
        for (const auto& contour : outline) paths.push_back(ContourGeometry::Flatten(contour, Spacing));
        PolygonCoverage metric(face, cell);
        for (std::size_t i = 0; i < candidate.size(); ++i)
        {
            auto& contour = candidate[i];
            if (std::ranges::all_of(contour, &OutlinePoint::OnCurve))
                continue;
            if (!BowlFit::Refine(contour, paths, i, metric, outline) && !fittedSides)
                FitRuns(contour, paths, i, metric, outline);
        }
        outline = std::move(candidate);
    }
}
