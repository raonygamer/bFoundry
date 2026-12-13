#pragma once

#include <cmath>
#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>

namespace foundry::text
{
    /// Point or vector in the two-dimensional glyph plane.
    struct FOUNDRY_API PolygonVertex
    {
        double X = {}, ///< Horizontal coordinate in texels.
            Y = {};    ///< Vertical coordinate in texels.

        /// Adds the coordinates component by component.
        ///
        /// @param b Second addend.
        /// @return Vector sum.
        PolygonVertex operator+(PolygonVertex b) const
        {
            return { X + b.X, Y + b.Y };
        }

        /// Subtracts the coordinates component by component.
        ///
        /// @param b Point to subtract.
        /// @return Vector from the supplied point to this point.
        PolygonVertex operator-(PolygonVertex b) const
        {
            return { X - b.X, Y - b.Y };
        }

        /// Scales both coordinates by the same factor.
        ///
        /// @param s Scale factor.
        /// @return Scaled vector.
        PolygonVertex operator*(double s) const
        {
            return { X * s, Y * s };
        }

        /// Computes the scalar product.
        ///
        /// @param b Second vector.
        /// @return Sum of the component products.
        double Dot(PolygonVertex b) const
        {
            return X * b.X + Y * b.Y;
        }

        /// Computes the signed area of the parallelogram spanned by two vectors.
        ///
        /// @param b Second vector.
        /// @return Determinant with this vector first.
        double Cross(PolygonVertex b) const
        {
            return X * b.Y - Y * b.X;
        }

        /// Measures the Euclidean norm.
        ///
        /// @return Length in texels.
        double GetLength() const
        {
            return std::hypot(X, Y);
        }
    };

    /// Oriented polygon boundary with an implicit edge back to its first point.
    using Ring = std::vector<PolygonVertex>;
    /// Collection of rings whose signed areas combine to represent a glyph.
    using Polygons = std::vector<Ring>;

    /// Compares polygon ink area per texel with source alpha, reusing raster scratch space.
    class FOUNDRY_API PolygonCoverage
    {
    public:
        /// Aggregate difference between a rasterized glyph and the source.
        struct Error
        {
            double Cost = {},           ///< Sum of squared coverage differences.
                Peak = {};              ///< Largest absolute coverage difference.
            unsigned OpaqueErrors = {}; ///< Texels classified differently at the near-opaque threshold.
        };

        /// Copies the cell alpha with a transparent one-texel margin.
        ///
        /// @param face Bitmap atlas and layout metrics, read only during this call.
        /// @param cell Glyph rectangle within the source atlas.
        PolygonCoverage(const BitmapFace& face, GlyphCell cell);
        /// Integrates signed edges and compares absolute coverage against the source.
        ///
        /// @param paths Oriented polygon boundaries in cell coordinates.
        /// @return Whole-glyph error without changing the cached reference.
        Error Measure(const Polygons& paths);
        /// Caches signed coverage for subsequent local edits.
        ///
        /// @param paths Reference boundaries in cell coordinates.
        /// @return Whole-glyph error for the new reference.
        Error SetReference(const Polygons& paths);
        /// Evaluates the signed area between a proposed span and the reference span.
        ///
        /// Call SetReference first. Peak conservatively includes the unchanged reference maximum.
        ///
        /// @param change Closed loop of the new span and reversed old span, or an empty ring for no change.
        /// @return Updated error without advancing the reference.
        Error MeasureChange(const Ring& change);

    private:
        /// Half-open bounds in the padded raster.
        struct Region
        {
            int Left,   ///< First column.
                Top,    ///< First row.
                Right,  ///< Column past the last.
                Bottom; ///< Row past the last.
        };

        /// Adds one boundary's signed area to the working raster.
        ///
        /// @param ring Oriented boundary in cell coordinates.
        /// @param region Padded raster bounds to update.
        void Accumulate(const Ring& ring, Region region);
        int width,                  ///< Padded raster stride.
            height;                 ///< Padded raster height.
        std::vector<double> target, ///< Normalized source alpha.
            work,                   ///< Signed area accumulated for the trial.
            reference;              ///< Signed coverage saved by SetReference.
        Error referenceError;       ///< Error of the most recent reference boundaries.
    };
}
