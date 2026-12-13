#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>
#include <optional>

namespace foundry::text
{
    /// Endpoint or control point of a quadratic glyph outline.
    struct FOUNDRY_API OutlinePoint
    {
        double X = {},     ///< Distance right of the cell origin in texels.
            Y = {};        ///< Distance down from the cell origin in texels.
        bool OnCurve = {}; ///< True for a point on the contour, false for a quadratic control.
    };

    /// Closed loop starting on the curve, with the last span returning to the first point.
    using Contour = std::vector<OutlinePoint>;
    /// Oriented contours of a glyph, including holes.
    using Outline = std::vector<Contour>;

    /// Reconstructs scalable outlines from the alpha of a bitmap glyph.
    class FOUNDRY_API OutlineTracer
    {
    public:
        /// Traces a supersampled ink mask, then compares polygonal and curved fits to the source coverage.
        ///
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        /// @return Contours in cell coordinates, or no value for invalid pixels, a cell outside the atlas,
        ///         dimensions outside 1 to 256 texels, or a failed or empty trace.
        static std::optional<Outline> Trace(const BitmapFace& face, GlyphCell cell);
    };
}
