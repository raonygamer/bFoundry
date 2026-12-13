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
    // Widens the 2D batch's quads of a font's outlined glyphs by a margin, so that their
    // edges' coverage, which reaches past the cells, is drawn. The widened vertices' U and V
    // are 2 and more: their integer part the cell's corner in texels, their fraction where
    // in the cell's tile of TileExtent texels.
    class FOUNDRY_API GlyphBatch
    {
    public:
        using Vertex = black::Batch2D::Vertex;

        GlyphBatch(int textureWidth, int textureHeight) :
            width(textureWidth),
            height(textureHeight)
        {
        }

        void Add(GlyphCell cell);

        unsigned GetTileExtent() const
        {
            return tileExtent;
        }

        // Writes into output the batch's vertices, original, widened where they draw a
        // glyph added; the rest as they are.
        void Expand(std::uint32_t primitive, std::span<const Vertex> original, std::span<Vertex> output) const;

    private:
        static constexpr unsigned Margin = 2;

        /// Widens one triangle whose texture coordinates identify an outlined glyph.
        /// @param triangle Three original vertices.
        /// @param output Corresponding vertices in the writable copy.
        /// @param previous Last cell verified in this batch, shared by adjacent triangles.
        void ExpandTriangle(const Vertex* triangle, Vertex* output, std::optional<GlyphCell>& previous) const;

        unsigned tileExtent = 0;
        int width;
        int height;
        std::set<GlyphCell> cells;
    };
}
