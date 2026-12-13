#pragma once

#include <foundry/Export.hpp>

#include <foundry/black/Draw2D.hpp>

#include <foundry/text/reconstruction/BitmapFace.hpp>

#include <foundry/interface/Draw2D.hpp>

#include <optional>
#include <set>
#include <span>

namespace foundry::text
{
    /// Widens the 2D batch's quads of a font's outlined glyphs by a margin, so that their edges' coverage, which
    /// reaches past the cells, is drawn. The widened vertices' U and V are 2 and more: their integer part the
    /// cell's corner in texels, their fraction where in the cell's tile of TileExtent texels.
    class FOUNDRY_API GlyphBatch
    {
    public:
        /// Position, color and UV data in BLACK's 2D batch format.
        using Vertex = black::Batch2D::Vertex;

        /// Establishes the mapping from normalized UVs to bitmap cells.
        ///
        /// @param textureWidth Bitmap width in texels.
        /// @param textureHeight Bitmap height in texels.
        GlyphBatch(int textureWidth, int textureHeight) :
            width(textureWidth),
            height(textureHeight)
        {
        }

        /// Registers an outlined glyph and grows the shared power-of-two encoding extent.
        ///
        /// @param cell Rectangle in the original bitmap.
        void Add(GlyphCell cell);

        /// Reads the denominator used for fractional UVs.
        ///
        /// @return Common encoding extent, zero before adding a glyph.
        unsigned GetTileExtent() const
        {
            return tileExtent;
        }

        /// Widens glyph triangles in a writable copy, preserving artwork and degenerate connectors.
        ///
        /// @note BLACK submits strips or quads. Three UV corners can still identify a glyph split across two
        ///       strip batches.
        /// @param primitive Batch topology, Strip or Quads.
        /// @param original Unmodified reference vertices.
        /// @param output Separate copy of the same vertices, at least as long as @p original.
        void Expand(std::uint32_t primitive, std::span<const Vertex> original, std::span<Vertex> output) const;

    private:
        static constexpr unsigned Margin = 2; ///< Extra bitmap texels covered on each side of a glyph.

        /// Widens one triangle whose texture coordinates identify an outlined glyph.
        /// @param triangle Three original vertices.
        /// @param output Corresponding vertices in the writable copy.
        /// @param previous Last cell verified in this batch, shared by adjacent triangles.
        void ExpandTriangle(const Vertex* triangle, Vertex* output, std::optional<GlyphCell>& previous) const;

        unsigned tileExtent = 0;   ///< Common power of two reserving space for cell margins.
        int width;                 ///< Original texture width in texels.
        int height;                ///< Original texture height in texels.
        std::set<GlyphCell> cells; ///< Bitmap rectangles backed by outlines.
    };
}
