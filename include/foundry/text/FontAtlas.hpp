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
    // A font's outlined glyphs, as the curve coverage material reads them, with the batch
    // widening and the letter spacing that go with them.
    //
    // Its data texture is of 32-bit words, at least as wide as the bitmap. Row 0 starts with
    // the bitmap's width and, above bit 16, its height, then the glyph tiles' extent and,
    // above bit 16, the scale's log2. Rows 1 to height hold the bitmap at their start. The
    // words after them, in order: for each texel of the bitmap, row by row, the index of its
    // glyph's record, 0 for artwork and empty texels; the records: the glyph's coverage
    // tile, a curve count, then each curve's three points, x and y each 16 bits of
    // (texels + 1) × 128. From the next row aligned to 2 × scale, the coverage tiles: each
    // glyph's coverage, scale texels to each of the bitmap's, of its cell and the 2 texels
    // around it, in one byte of each word, the four bytes holding four planes of tiles. A
    // tile's word has its x in bits 0 to 13, its y in 14 to 27, and its plane, the
    // component a sample returns it in, in 28 and 29. The tiles are aligned to 2 × scale,
    // so that the texture's levels after the first, log2(scale) + 1 of them, average each
    // tile's coverage alone.
    class FOUNDRY_API FontAtlas
    {
    public:
        // The atlas of source's outlined glyphs in face, its coverage at scale, a power of
        // two, or the finest lower one that fits; none where it has no outlined glyph, or
        // would not fit in 4096 by 4096 texels.
        static std::unique_ptr<FontAtlas> Create(const FontSource& source, const FontFace& face, std::uint32_t scale);

        const GlyphBatch& GetBatch() const noexcept
        {
            return batch;
        }

        LetterSpacing& GetSpacing() noexcept
        {
            return spacing;
        }

        std::uint32_t GetWidth() const noexcept
        {
            return width;
        }

        std::uint32_t GetHeight() const noexcept
        {
            return height;
        }

        // The coverage tiles' texels to each of the bitmap's.
        std::uint32_t GetScale() const noexcept
        {
            return scale;
        }

        std::uint32_t GetLevels() const noexcept
        {
            return levels;
        }

        // The data texture's words, GetWidth() by GetHeight(), then its other levels'.
        const std::vector<std::uint32_t>& GetTexels() const noexcept
        {
            return texels;
        }

    private:
        FontAtlas(const FontSource& source) :
            spacing(source.TableEnd),
            batch(source.Width, source.Height)
        {
        }

        LetterSpacing spacing;
        GlyphBatch batch;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint32_t scale = 1;
        std::uint32_t levels = 1;
        std::vector<std::uint32_t> texels;
    };
}
