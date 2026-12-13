#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>

namespace foundry::text
{
    /// Simplifies curved glyph borders against measured texel coverage.
    class FOUNDRY_API BorderFit
    {
    public:
        /// Tries rounded bowls and, where needed, merges neighboring spans in small glyphs.
        ///
        /// Cells larger than 32 texels on either axis and outlines with more than six contours are left
        /// unchanged.
        ///
        /// @param outline Traced contours in cell-local texel coordinates, replaced only for accepted fits.
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        /// @param fittedSides True if a rounded side model already accounts for the curves, disabling span
        ///        merging.
        static void Refine(Outline& outline, const BitmapFace& face, GlyphCell cell, bool fittedSides);
    };
}
