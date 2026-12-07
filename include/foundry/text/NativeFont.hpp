#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace runner
{
    class Presentation;
}

namespace foundry::text
{
    // A glyph of a NativeFont, laid out: its quad from the line's top left, in units, and
    // where its pixels are on the font's image, in texels, which the image's extent, as it is
    // when they are drawn, brings to 0 to 1: the image grows, its glyphs where they were.
    struct NativeGlyph
    {
        float Left = 0.f;
        float Top = 0.f;
        float Right = 0.f;
        float Bottom = 0.f;
        float U0 = 0.f;
        float V0 = 0.f;
        float U1 = 0.f;
        float V1 = 0.f;
    };

    // A TrueType font of the runtime's own, which bRunner draws natively, in order with the
    // game's drawing (runner::Presentation's native drawing), rather than through the game's
    // fonts. A line of it is as high as its size, the font's ascent and descent filling it.
    // It is measured by its glyphs' advances, the same at any size, and drawn from glyphs
    // rasterized at the pixel size they show at, as first needed, kept in one image, which
    // grows to MostImage and starts again once full. On the title's thread.
    class FOUNDRY_API NativeFont
    {
    public:
        static constexpr std::uint32_t FirstImage = 512;
        static constexpr std::uint32_t MostImage = 2048;

        // Where a line's capitals stand: their top and height down from its top, in units.
        struct Capitals
        {
            float Top = 0.f;
            float Height = 0.f;
        };

        // The font in file; none where FreeType cannot read it.
        static std::unique_ptr<NativeFont> load(const std::filesystem::path& file);

        ~NativeFont();
        NativeFont(const NativeFont&) = delete;
        NativeFont& operator=(const NativeFont&) = delete;

        // How wide text, UTF-8, is at size, in units.
        float measure(std::string_view text, float size) const;
        Capitals capitals(float size) const;

        // Appends text's glyphs, UTF-8, at size, shown at pixels a unit: each on whole
        // pixels from the line's top left, which the caller puts on a whole pixel.
        void layout(std::string_view text, float size, float pixels, std::vector<NativeGlyph>& glyphs);

        // The image's width and height, in texels.
        std::uint32_t extent() const noexcept
        {
            return m_Extent;
        }

        // How many times the image has been emptied, its glyphs laid out before then no longer
        // on it.
        std::uint32_t generation() const noexcept
        {
            return m_Generation;
        }

        // The image the glyphs read, made and brought up to date through presentation, on
        // the thread that draws, before the glyphs laid out since are drawn: its number, or
        // 0 where there is none.
        std::uint32_t image(runner::Presentation& presentation);

    private:
        struct Handles;

        // A glyph rasterized at a size: where its pixels are on the image, and where they
        // stand from the pen on the baseline, in pixels.
        struct Raster
        {
            std::uint16_t X = 0;
            std::uint16_t Y = 0;
            std::uint16_t Width = 0;
            std::uint16_t Height = 0;
            std::int16_t Left = 0;
            std::int16_t Top = 0;
        };

        explicit NativeFont(std::unique_ptr<Handles> handles);

        // A character's advance, in units of the em.
        float advance(char32_t character) const;
        // The character's glyph at ppem, in 1/64 pixels, rasterized onto the image where it is
        // not yet; none where it does not fit.
        const Raster* raster(char32_t character, std::uint32_t ppem);
        // Room for a glyph of width by height on the image, growing it, or emptying it once it
        // is as large as it gets: false where the glyph is larger than the image.
        bool place(std::uint32_t width, std::uint32_t height, std::uint16_t& x, std::uint16_t& y);
        void clearImage(std::uint32_t extent);

        std::unique_ptr<Handles> m_Handles;
        // The em in font units, and the line's ascent and height in ems.
        float m_UnitsPerEm = 1.f;
        float m_Ascent = 0.f;
        float m_Line = 1.f;
        float m_CapitalHeight = 0.f;
        mutable std::unordered_map<char32_t, float> m_Advances;
        // Keyed by the character and its size.
        std::unordered_map<std::uint64_t, Raster> m_Rasters;
        // The image's texels, BGRA8, white with the glyphs' coverage as alpha, and where the
        // next glyph goes: along the shelf at m_ShelfTop, m_ShelfHeight high.
        std::uint32_t m_Extent = 0;
        std::vector<std::uint8_t> m_Texels;
        std::uint32_t m_PenX = 0;
        std::uint32_t m_ShelfTop = 0;
        std::uint32_t m_ShelfHeight = 0;
        bool m_Changed = false;
        std::uint32_t m_Generation = 0;
        // bRunner's image, what it was made through, and the extent it was made at.
        std::uint32_t m_Image = 0;
        runner::Presentation* m_Presentation = nullptr;
        std::uint32_t m_ImageExtent = 0;
    };
}
