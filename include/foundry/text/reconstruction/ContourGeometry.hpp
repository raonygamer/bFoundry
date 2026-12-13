#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>
#include <foundry/text/reconstruction/PolygonCoverage.hpp>

namespace foundry::text
{
    /// Samples quadratic glyph contours and checks polygon topology.
    class FOUNDRY_API ContourGeometry
    {
    public:
        /// Appends samples of a line or quadratic, including its start and excluding its end.
        ///
        /// @param points Destination ring, preserving existing vertices.
        /// @param start Point on the outline.
        /// @param control Quadratic control, set to the end point for a line to preserve sample spacing.
        /// @param end Next point on the outline.
        /// @param curve True for a quadratic Bézier span.
        /// @param spacing Positive target sample interval in texels.
        static void AppendSpan(Ring& points, PolygonVertex start, PolygonVertex control, PolygonVertex end, bool curve, double spacing);
        /// Samples a closed contour at approximately uniform intervals along each span.
        ///
        /// @param contour Contour beginning on the curve, with at most one control per span.
        /// @param spacing Positive target sample interval in texels.
        /// @return Ring with implicit closure.
        static Ring Flatten(const Contour& contour, double spacing = .25);
        /// Checks for edge crossings and changes to the nesting of contours.
        ///
        /// @param paths Nonempty candidate rings in original contour order.
        /// @param original Traced outline before fitting.
        /// @return True if the sampled boundaries preserve the original topology.
        static bool PreservesTopology(const Polygons& paths, const Outline& original);
    };
}
