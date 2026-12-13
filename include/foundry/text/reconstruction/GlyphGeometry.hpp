#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/CoverageField.hpp>
#include <foundry/text/reconstruction/EdgeFit.hpp>

namespace foundry::text
{
    /// Classifies subtexel samples for the binary image passed to the outline tracer.
    class FOUNDRY_API GlyphGeometry
    {
    public:
        /// Fits local edges and builds an independent coverage field for a glyph.
        ///
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        GlyphGeometry(const BitmapFace& face, GlyphCell cell);
        /// Combines nearby edge estimates with interpolated coverage according to fit confidence.
        ///
        /// @param x Horizontal offset from the first texel center within the tracing margin.
        /// @param y Vertical offset from the first texel center within the tracing margin.
        /// @return True for a point classified as ink.
        bool Contains(double x, double y) const;

    private:
        /// Source alpha and local geometry around a single texel.
        struct Texel
        {
            double Coverage = {};   ///< Fractional ink coverage from the source alpha.
            double Confidence = {}; ///< Weight of the edge model relative to the coverage field.
            EdgeFit Edge;           ///< Fitted boundary for a mixed texel.

            /// Tests whether a boundary passes through the texel.
            ///
            /// @return True for coverage strictly between zero and one.
            bool IsMixed() const
            {
                return Coverage > 0. && Coverage < 1.;
            }
        };

        CoverageField coverage;    ///< Interpolated ink field used where edge fits are uncertain.
        int stride;                ///< Row stride including two texels of padding on each side.
        std::vector<Texel> texels; ///< Padded texel models in raster order.
    };
}
