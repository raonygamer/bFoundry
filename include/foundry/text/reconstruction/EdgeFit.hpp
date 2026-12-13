#pragma once

#include <array>
#include <foundry/Export.hpp>
#include <limits>

namespace foundry::text
{
    /// Local half-plane, strip or square corner explaining a partially covered texel.
    struct FOUNDRY_API EdgeFit
    {
        double NormalX = {}, ///< Horizontal normal component or corner sign.
            NormalY = {},    ///< Vertical normal component or corner sign.
            Lower = {},      ///< Minimum projection or signed corner x limit.
            Upper = {};      ///< Maximum projection or signed corner y limit.
        /// Weighted squared coverage error including a penalty for model complexity.
        double Error = std::numeric_limits<double>::infinity();
        int Polarity = 1; ///< Positive for ink inside the model, negative for its complement.
        bool Corner = {}; ///< True when the limits describe perpendicular edges.

        /// Evaluates the nearest supporting edge in local coordinates.
        ///
        /// @param x Horizontal offset from the central texel center.
        /// @param y Vertical offset from the central texel center.
        /// @return Signed offset in texels, positive on the ink side.
        double Distance(double x, double y) const;
        /// Fits a boundary allowing for half a step of four-bit alpha quantization.
        ///
        /// @param coverage Normalized coverage of a 3 by 3 neighborhood in row-major order with a partially
        ///        covered center.
        /// @return Lowest-scoring local model.
        static EdgeFit Fit(const std::array<double, 9>& coverage);
    };
}
