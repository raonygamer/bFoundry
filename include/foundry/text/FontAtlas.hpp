#pragma once

#include <foundry/Export.hpp>

#include <foundry/text/FontFace.hpp>
#include <foundry/text/FontSource.hpp>
#include <foundry/text/GlyphBatch.hpp>
#include <foundry/text/LetterSpacing.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace foundry::text
{
    /// A font's outlined glyphs, as the curve coverage material reads them, with the batch widening and the
    /// letter spacing that go with them.
    ///
    /// Its data texture is of 32-bit words, at least as wide as the bitmap. Row 0 starts with the bitmap's width
    /// and, above bit 16, its height, then the glyph tiles' extent and, above bit 16, the scale's log2. Rows 1 to
    /// height hold the bitmap at their start. The words after them, in order: for each texel of the bitmap, row
    /// by row, the index of its glyph's record, 0 for artwork and empty texels; the records: the glyph's coverage
    /// tile, a curve count, then each curve's three points, x and y each 16 bits of (texels + 1) × 128. From the
    /// next row aligned to 2 × scale, the coverage tiles: each glyph's coverage, scale texels to each of the
    /// bitmap's, of its cell and the 2 texels around it, in one byte of each word, the four bytes holding four
    /// planes of tiles. A tile's word has its x in bits 0 to 13, its y in 14 to 27, and its plane, the component
    /// a sample returns it in, in 28 and 29. The tiles are aligned to 2 × scale, so that the texture's levels
    /// after the first, log2(scale) + 1 of them, average each tile's coverage alone.
    class FOUNDRY_API FontAtlas
    {
    public:
        /// Packs the source bitmap, outline records and coverage tiles, reducing the power-of-two scale until
        /// they fit.
        ///
        /// @param source Decoded bitmap, glyph metrics and spacing targets.
        /// @param face Matching scalable face used exclusively during construction.
        /// @param scale Requested coverage texels per source texel, rounded down to a power of two with a minimum
        ///        of one.
        /// @return Owned atlas or null if no glyph has an outline or the data cannot fit in 4096 by 4096 texels.
        static std::unique_ptr<FontAtlas> Create(const FontSource& source, const FontFace& face, std::uint32_t scale);

        /// Locates the matching batch expansion rules.
        ///
        /// @return The atlas's registered outline cells and UV encoding.
        const GlyphBatch& GetBatch() const noexcept
        {
            return batch;
        }

        /// Provides the adjustments derived while building the atlas.
        ///
        /// @return Owned spacing controller for the original glyph table.
        LetterSpacing& GetSpacing() noexcept
        {
            return spacing;
        }

        /// Reads the packed texture width.
        ///
        /// @return Base-level columns in texels.
        std::uint32_t GetWidth() const noexcept
        {
            return width;
        }

        /// Reads the packed texture height.
        ///
        /// @return Base-level rows including data and coverage tiles.
        std::uint32_t GetHeight() const noexcept
        {
            return height;
        }

        /// Checks the resolution that actually fit.
        ///
        /// @return Coverage tile texels per original bitmap texel.
        std::uint32_t GetScale() const noexcept
        {
            return scale;
        }

        /// Determines how many resolutions to upload.
        ///
        /// @return Number of levels including the base image.
        std::uint32_t GetLevels() const noexcept
        {
            return levels;
        }

        /// Exposes the complete packed texture.
        ///
        /// @return Owned words in row order, base level first followed by successively smaller levels.
        const std::vector<std::uint32_t>& GetTexels() const noexcept
        {
            return texels;
        }

    private:
        /// Prepares batch and spacing data before packing.
        ///
        /// @param source Captured bitmap dimensions and glyph table identity.
        FontAtlas(const FontSource& source) :
            spacing(source.TableEnd),
            batch(source.Width, source.Height)
        {
        }

        LetterSpacing spacing;             ///< Reversible side bearings for captured letters.
        GlyphBatch batch;                  ///< Widening rules for cells backed by outlines.
        std::uint32_t width = 0;           ///< Packed base level width in texels.
        std::uint32_t height = 0;          ///< Packed base level height in texels.
        std::uint32_t scale = 1;           ///< Power-of-two coverage supersampling factor.
        std::uint32_t levels = 1;          ///< Count of stored mip levels including the base.
        std::vector<std::uint32_t> texels; ///< Contiguous encoded texture levels.
    };
}
