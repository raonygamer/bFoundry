#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/Outline.hpp>

namespace foundry::text
{
    /// Isolates disconnected ink regions for independent polygon fitting.
    class FOUNDRY_API GlyphRegions
    {
    public:
        /// Refines components whose contours can be assigned to separate bounding boxes.
        ///
        /// @param outline Traced contours in cell-local texel coordinates, replaced only for accepted fits.
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        static void Refine(Outline& outline, const BitmapFace& face, GlyphCell cell);

    private:
        /// Flood-fills eight-connected nontransparent texels.
        ///
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        /// @return Component rectangles in atlas coordinates, or the full cell if their bounds overlap.
        static std::vector<GlyphCell> Separate(const BitmapFace& face, GlyphCell cell);
    };
}
