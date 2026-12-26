#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace foundry::host
{
    class Presentation;
}

namespace foundry::text
{
    /// A glyph of a NativeFont, laid out: its quad from the line's top left, in units, and where its pixels are
    /// on the font's image, in texels, which the image's extent, as it is when they are drawn, brings to 0 to 1:
    /// the image grows, its glyphs where they were.
    struct NativeGlyph
    {
        float Left = 0.f;   ///< Left edge from the line origin in layout units.
        float Top = 0.f;    ///< Top edge from the line origin in layout units.
        float Right = 0.f;  ///< Exclusive right edge in layout units.
        float Bottom = 0.f; ///< Exclusive bottom edge in layout units.
        float U0 = 0.f;     ///< First image column in texels.
        float V0 = 0.f;     ///< First image row in texels.
        float U1 = 0.f;     ///< Column past the last covered texel.
        float V1 = 0.f;     ///< Row past the last covered texel.
    };

    /// Draws a runtime TrueType face in order with the game's native presentation commands. The requested line
    /// size spans ascent and descent. Advances are size independent in ems, while coverage is rasterized at the
    /// displayed size and cached in a growing square image.
    ///
    /// @note Use on the title thread. Once MostImage is full the cache starts over, invalidating earlier layouts.
    class FOUNDRY_API NativeFont
    {
    public:
        static constexpr std::uint32_t FirstImage = 512; ///< Initial side length of the glyph image in texels.
        static constexpr std::uint32_t MostImage = 2048; ///< Largest side length before recycling the image.

        /// Where a line's capitals stand: their top and height down from its top, in units.
        struct Capitals
        {
            float Top = 0.f;    ///< Distance from the top of the line to the tops of capitals.
            float Height = 0.f; ///< Height of capital letters in layout units.
        };

        /// Reads the first scalable face in a font file.
        ///
        /// @param file Host font filename.
        /// @return Owned font or null if unavailable, unreadable or unscalable.
        static std::unique_ptr<NativeFont> Load(const runner::package::Path& file);

        /// Releases the presentation image and FreeType state.
        ~NativeFont();
        /// Keeps raster and presentation resources under one owner.
        NativeFont(const NativeFont&) = delete;
        /// Keeps raster and presentation resources under one owner.
        NativeFont& operator=(const NativeFont&) = delete;

        /// Measures a UTF-8 line by unhinted advances.
        ///
        /// @param text UTF-8 line to process.
        /// @param size Positive line height in layout units.
        /// @return Width in layout units.
        float Measure(std::string_view text, float size) const;
        /// Computes capital placement at the requested line height.
        ///
        /// @param size Positive line height in layout units.
        /// @return Top offset and height in layout units.
        Capitals GetCapitals(float size) const;

        /// Appends pixel-aligned glyph quads, skipping missing images and sizes below one pixel per em.
        ///
        /// @note Place the line origin on a whole pixel. A change to GetGeneration invalidates earlier quads.
        /// @param text UTF-8 line to process.
        /// @param size Positive line height in layout units.
        /// @param pixels Output pixels per layout unit, ignored when nonpositive.
        /// @param glyphs Destination retaining any preceding quads.
        void Layout(std::string_view text, float size, float pixels, std::vector<NativeGlyph>& glyphs);

        /// Reads the current image dimensions.
        ///
        /// @return Width and height of the square atlas in texels.
        std::uint32_t GetExtent() const noexcept
        {
            return extent;
        }

        /// Detects a full cache reset.
        ///
        /// @return Number of times old rasters were discarded, unchanged on growth.
        std::uint32_t GetGeneration() const noexcept
        {
            return generation;
        }

        /// @return Tightly packed BGRA8 atlas, valid until the next layout.
        std::span<const std::byte> GetTexels() const noexcept
        {
            return std::as_bytes(std::span(texels));
        }

        /// @return Atlas revision including additions that preserve previously laid out quads.
        std::uint64_t GetRevision() const noexcept
        {
            return revision;
        }

        /// Creates or updates the native image before drawing newly laid-out glyphs.
        ///
        /// @note Call on the drawing thread using the same presentation service throughout the font's life.
        /// @param display Presentation service that outlives the font.
        /// @return Image identifier or zero on creation failure.
        std::uint32_t Image(foundry::host::Presentation& display);

    private:
        /// Private native face and its backing file data.
        struct Handles;

        /// A glyph rasterized at a size: where its pixels are on the image, and where they stand from the pen on
        /// the baseline, in pixels.
        struct Raster
        {
            std::uint16_t X = 0;      ///< First column on the atlas.
            std::uint16_t Y = 0;      ///< First row on the atlas.
            std::uint16_t Width = 0;  ///< Covered columns in pixels.
            std::uint16_t Height = 0; ///< Covered rows in pixels.
            std::int16_t Left = 0;    ///< Horizontal bearing from the pen in pixels.
            std::int16_t Top = 0;     ///< Pixels from the baseline up to the top of the bitmap.
        };

        /// Derives line metrics and initializes an empty image.
        ///
        /// @param loaded Ownership of a loaded scalable face.
        explicit NativeFont(std::unique_ptr<Handles> loaded);

        /// Caches unscaled advance widths by code point.
        ///
        /// @param character Unicode code point to query.
        /// @return Horizontal advance in ems.
        float Advance(char32_t character) const;
        /// Finds or rasterizes one character at a particular pixel density.
        ///
        /// @param character Unicode code point to query.
        /// @param ppem Size of one em in 1/64 pixel units.
        /// @return Borrowed entry until a cache reset, null on size, rasterization or placement failure.
        const Raster* GetRaster(char32_t character, std::uint32_t ppem);
        /// Reserves a padded rectangle, growing or recycling the image if needed.
        ///
        /// @param width Bitmap width before padding.
        /// @param height Bitmap height before padding.
        /// @param x Receives the image column of the first glyph pixel.
        /// @param y Receives the image row of the first glyph pixel.
        /// @return False if the padded glyph exceeds the maximum image size.
        bool Place(std::uint32_t width, std::uint32_t height, std::uint16_t& x, std::uint16_t& y);
        /// Resets pixel storage to transparent white and restarts shelf packing.
        ///
        /// @param side New image side length in texels.
        void ClearImage(std::uint32_t side);

        std::unique_ptr<Handles> handles; ///< Owned file bytes and FreeType state.
        /// Font design units in one em.
        float unitsPerEm = 1.f;
        float ascent = 0.f;        ///< Baseline position below the line top in ems.
        float line = 1.f;          ///< Combined ascender and descender height in ems.
        float capitalHeight = 0.f; ///< Height in ems from the font or estimated at 70 percent of ascent.
        /// Unhinted character advances independent of pixel density.
        mutable std::unordered_map<char32_t, float> advances;
        /// Keyed by the character and its size.
        std::unordered_map<std::uint64_t, Raster> rasters;
        /// Current image side length.
        std::uint32_t extent = 0;
        std::vector<std::uint8_t> texels; ///< White BGRA8 pixels with coverage in alpha.
        std::uint32_t penX = 0;           ///< Next free horizontal position on this shelf.
        std::uint32_t shelfTop = 0;       ///< First row of the current packing shelf.
        std::uint32_t shelfHeight = 0;    ///< Tallest padded glyph on the shelf.
        std::uint64_t revision = 0;       ///< Version of the CPU image.
        bool changed = false;             ///< Whether CPU pixel data needs uploading.
        std::uint32_t generation = 0;     ///< Counter invalidating quads after image recycling.
        /// Presentation image identifier, zero until created.
        std::uint32_t image = 0;
        foundry::host::Presentation* presentation = nullptr; ///< Borrowed owner of the native image.
        std::uint32_t imageExtent = 0;                       ///< Side length of the last created native image.
    };
}
