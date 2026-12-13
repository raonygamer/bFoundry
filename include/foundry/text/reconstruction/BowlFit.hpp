#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    /// Fits a rounded box to a single closed glyph bowl.
    class FOUNDRY_API BowlFit
    {
    public:
        /// Tests a rounded replacement while preserving winding, nesting and coverage.
        ///
        /// @param contour Working contour to refine in place.
        /// @param paths Oriented boundaries, updated at the specified index for each accepted fit.
        /// @param index Position of the contour in both the working paths and the original outline.
        /// @param coverage Coverage evaluator for the entire glyph.
        /// @param original Traced outline used to check contour nesting.
        /// @return True if both the contour and its sampled boundary were replaced.
        static bool Refine(Contour& contour, Polygons& paths, std::size_t index, PolygonCoverage& coverage, const Outline& original);
    };
}
