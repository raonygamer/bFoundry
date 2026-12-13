#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/ContourGeometry.hpp>

namespace foundry::text
{
    /// Closed chain of axis-aligned sides joined by optional quadratic corners.
    class FOUNDRY_API RoundedContour
    {
    public:
        /// Straight side and the rounding at its initial corner.
        struct Side
        {
            unsigned Direction = {}; ///< Direction index in the order right, down, left, up.
            double Offset = {},      ///< Constant x of a vertical side or y of a horizontal side.
                IncomingRadius = {}, ///< Requested distance back along the preceding side.
                OutgoingRadius = {}; ///< Requested distance forward along this side.
        };

        /// Groups similar sampled tangents and estimates side positions and radii.
        ///
        /// @param contour Traced loop to sample.
        /// @return Initial model, or no value if the contour cannot form alternating horizontal and vertical
        ///         runs.
        static std::optional<RoundedContour> Detect(const Contour& contour);
        /// Builds the quadratic contour and sampled boundary, shortening radii to fit adjacent sides.
        ///
        /// @param contour Destination cleared before rendering the quadratic spans.
        /// @param boundary Destination cleared before sampling the spans.
        /// @return False for a collapsed or reversed side or too few boundary vertices. Outputs may then be
        ///         partial.
        bool Render(Contour& contour, Ring& boundary) const;

        /// Exposes model parameters for fitting.
        ///
        /// @return Mutable side list owned by this model.
        std::vector<Side>& GetSides()
        {
            return sides;
        }

    private:
        /// Intersects a side with the preceding side before rounding.
        ///
        /// @param index Side position in the closed chain.
        /// @return Unrounded starting corner.
        PolygonVertex Corner(std::size_t index) const;
        std::vector<Side> sides; ///< Sides in traversal order around the outline.
    };
}
