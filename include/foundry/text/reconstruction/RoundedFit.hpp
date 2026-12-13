#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>

namespace foundry::text
{
    /// Optimizes rounded axis-aligned glyphs against source coverage.
    class FOUNDRY_API RoundedFit
    {
    public:
        /// Fits all curved contours together, testing ink error and topology before replacing the outline.
        ///
        /// @param outline Traced contours in cell-local texel coordinates, replaced only for accepted fits.
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        /// @return True if an improved rounded outline was accepted.
        static bool Refine(Outline& outline, const BitmapFace& face, GlyphCell cell);
    };
}
