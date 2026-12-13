#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

namespace foundry::text
{
    /// Reconstructs a continuous ink field from quantized glyph coverage.
    class FOUNDRY_API CoverageField
    {
    public:
        /// Refines coverage samples to reproduce source texel averages under interpolation.
        ///
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        CoverageField(const BitmapFace& face, GlyphCell cell);
        /// Bilinearly interpolates the padded field with clamping at its edges.
        ///
        /// @param x Horizontal displacement from the first texel center.
        /// @param y Vertical displacement from the first texel center.
        /// @return Ink estimate that can overshoot the unit interval after refinement.
        float Sample(double x, double y) const;

    private:
        int width,                 ///< Padded row stride in texels.
            height;                ///< Row count including the margin.
        std::vector<float> values; ///< Refined samples in row-major order with a one-texel margin.
    };
}
