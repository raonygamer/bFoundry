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
    // Its data texture is as wide as the bitmap, of 32-bit words: row 0 starts with the
    // bitmap's height and, above bit 16, the glyph tiles' extent; rows 1 to height hold the
    // bitmap; the next height rows, for each texel of the bitmap, the index of its glyph's
    // record, 0 for artwork and empty texels; then the records: a curve count, then each
    // curve's three points, x and y each 16 bits of (texels + 1) × 128.
    class FOUNDRY_API FontAtlas
    {
    public:
        // The atlas of source's outlined glyphs in face; none where it has none, or would
        // be taller than 4096 rows.
        static std::unique_ptr<FontAtlas> create(const FontSource& source, const FontFace& face);

        const GlyphBatch& batch() const noexcept
        {
            return m_Batch;
        }

        LetterSpacing& spacing() noexcept
        {
            return m_Spacing;
        }

        std::uint32_t width() const noexcept
        {
            return m_Width;
        }

        std::uint32_t height() const noexcept
        {
            return m_Height;
        }

        // The data texture's words, width() by height().
        const std::vector<std::uint32_t>& texels() const noexcept
        {
            return m_Texels;
        }

    private:
        FontAtlas(const FontSource& source) :
            m_Spacing(source.TableEnd),
            m_Batch(source.Width, source.Height)
        {
        }

        LetterSpacing m_Spacing;
        GlyphBatch m_Batch;
        std::uint32_t m_Width = 0;
        std::uint32_t m_Height = 0;
        std::vector<std::uint32_t> m_Texels;
    };
}
