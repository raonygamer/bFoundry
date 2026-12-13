#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>
#include <foundry/text/reconstruction/PolygonCoverage.hpp>

namespace foundry::text
{
    /// Reconstructs straight-sided outlines when coverage supports sharp corners.
    class FOUNDRY_API PolygonFit
    {
    public:
        /// Optimizes polygon vertices and checks coverage and topology against the traced curves.
        ///
        /// @param outline Traced contours in cell-local texel coordinates, replaced only for accepted fits.
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        /// @param residual Optional destination for the final error, written on success.
        /// @return True if a polygonal outline was accepted.
        static bool Refine(Outline& outline, const BitmapFace& face, GlyphCell cell, PolygonCoverage::Error* residual = nullptr);
    };
}
