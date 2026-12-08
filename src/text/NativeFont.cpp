#include <foundry/text/NativeFont.hpp>

#include <foundry/Logger.hpp>
#include <foundry/text/Utf8.hpp>

#include <runner/Presentation.hpp>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_ADVANCES_H
#include FT_TRUETYPE_TABLES_H

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

namespace foundry::text
{
    struct NativeFont::Handles
    {
        FT_Library Library = nullptr;
        FT_Face Face = nullptr;
        std::vector<FT_Byte> Bytes;
        // The size the face is set to, in 1/64 pixels.
        std::uint32_t Ppem = 0;

        ~Handles()
        {
            if (Face)
            {
                FT_Done_Face(Face);
            }
            if (Library)
            {
                FT_Done_FreeType(Library);
            }
        }
    };

    namespace
    {
        // Between glyphs on the image, so that filtering one does not reach the next.
        constexpr std::uint32_t Padding = 1;

        std::uint64_t rasterKey(char32_t character, std::uint32_t ppem) noexcept
        {
            return std::uint64_t{ ppem } << 32 | character;
        }
    }

    std::unique_ptr<NativeFont> NativeFont::load(const std::filesystem::path& file)
    {
        auto handles = std::make_unique<Handles>();
        std::ifstream stream(file, std::ios::binary);
        handles->Bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        if (handles->Bytes.empty() || FT_Init_FreeType(&handles->Library) != 0 || FT_New_Memory_Face(handles->Library, handles->Bytes.data(), static_cast<FT_Long>(handles->Bytes.size()), 0, &handles->Face) != 0 || !FT_IS_SCALABLE(handles->Face))
        {
            Logger::warn("text: native font {} not loaded", file.filename().string());
            return nullptr;
        }
        return std::unique_ptr<NativeFont>(new NativeFont(std::move(handles)));
    }

    NativeFont::NativeFont(std::unique_ptr<Handles> handles) :
        m_Handles(std::move(handles))
    {
        const FT_Face face = m_Handles->Face;
        m_UnitsPerEm = static_cast<float>(face->units_per_EM);
        const float ascent = static_cast<float>(face->ascender);
        const float descent = static_cast<float>(-face->descender);
        m_Line = std::max(ascent + descent, 1.f) / m_UnitsPerEm;
        m_Ascent = ascent / m_UnitsPerEm;
        const auto* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(face, FT_SFNT_OS2));
        m_CapitalHeight = (os2 && os2->sCapHeight > 0 ? static_cast<float>(os2->sCapHeight) : ascent * 0.7f) / m_UnitsPerEm;
        clearImage(FirstImage);
        Logger::info("text: native font {} {}", face->family_name ? face->family_name : "?", face->style_name ? face->style_name : "");
    }

    NativeFont::~NativeFont()
    {
        if (m_Image != 0)
        {
            m_Presentation->destroyNativeImage(m_Image);
        }
    }

    float NativeFont::advance(char32_t character) const
    {
        if (const auto found = m_Advances.find(character); found != m_Advances.end())
        {
            return found->second;
        }
        FT_Fixed units = 0;
        const FT_UInt index = FT_Get_Char_Index(m_Handles->Face, character);
        FT_Get_Advance(m_Handles->Face, index, FT_LOAD_NO_SCALE, &units);
        const float advance = static_cast<float>(units) / m_UnitsPerEm;
        m_Advances.emplace(character, advance);
        return advance;
    }

    float NativeFont::measure(std::string_view text, float size) const
    {
        // A line of size holds m_Line ems.
        const float em = size / m_Line;
        float width = 0.f;
        while (!text.empty())
        {
            width += advance(nextCodePoint(text)) * em;
        }
        return width;
    }

    NativeFont::Capitals NativeFont::capitals(float size) const
    {
        const float em = size / m_Line;
        return { (m_Ascent - m_CapitalHeight) * em, m_CapitalHeight * em };
    }

    void NativeFont::layout(std::string_view text, float size, float pixels, std::vector<NativeGlyph>& glyphs)
    {
        if (pixels <= 0.f)
        {
            return;
        }
        const float em = size / m_Line;
        const auto ppem = static_cast<std::uint32_t>(std::lround(em * pixels * 64.f));
        if (ppem < 64)
        {
            return;
        }
        // The baseline on a whole pixel.
        const float baseline = std::round(m_Ascent * em * pixels);
        float pen = 0.f;
        while (!text.empty())
        {
            const char32_t character = nextCodePoint(text);
            if (const Raster* const glyph = raster(character, ppem); glyph && glyph->Width != 0)
            {
                const float left = std::round(pen) + static_cast<float>(glyph->Left);
                const float top = baseline - static_cast<float>(glyph->Top);
                glyphs.push_back({
                    .Left = left / pixels,
                    .Top = top / pixels,
                    .Right = (left + static_cast<float>(glyph->Width)) / pixels,
                    .Bottom = (top + static_cast<float>(glyph->Height)) / pixels,
                    .U0 = static_cast<float>(glyph->X),
                    .V0 = static_cast<float>(glyph->Y),
                    .U1 = static_cast<float>(glyph->X + glyph->Width),
                    .V1 = static_cast<float>(glyph->Y + glyph->Height),
                });
            }
            pen += advance(character) * em * pixels;
        }
    }

    const NativeFont::Raster* NativeFont::raster(char32_t character, std::uint32_t ppem)
    {
        const std::uint64_t key = rasterKey(character, ppem);
        if (const auto found = m_Rasters.find(key); found != m_Rasters.end())
        {
            return &found->second;
        }
        const FT_Face face = m_Handles->Face;
        if (m_Handles->Ppem != ppem)
        {
            if (FT_Set_Char_Size(face, 0, static_cast<FT_F26Dot6>(ppem), 72, 72) != 0)
            {
                return nullptr;
            }
            m_Handles->Ppem = ppem;
        }
        if (FT_Load_Char(face, character, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
        {
            return nullptr;
        }
        const FT_Bitmap& bitmap = face->glyph->bitmap;
        Raster made = { .Left = static_cast<std::int16_t>(face->glyph->bitmap_left), .Top = static_cast<std::int16_t>(face->glyph->bitmap_top) };
        if (bitmap.width != 0 && bitmap.rows != 0 && bitmap.pixel_mode == FT_PIXEL_MODE_GRAY)
        {
            std::uint16_t x = 0;
            std::uint16_t y = 0;
            if (!place(bitmap.width, bitmap.rows, x, y))
            {
                return nullptr;
            }
            made.X = x;
            made.Y = y;
            made.Width = static_cast<std::uint16_t>(bitmap.width);
            made.Height = static_cast<std::uint16_t>(bitmap.rows);
            for (std::uint32_t row = 0; row < bitmap.rows; row++)
            {
                const unsigned char* coverage = bitmap.buffer + static_cast<std::ptrdiff_t>(row) * bitmap.pitch;
                std::uint8_t* texel = m_Texels.data() + (std::size_t{ y + row } * m_Extent + x) * 4;
                for (std::uint32_t column = 0; column < bitmap.width; column++, texel += 4)
                {
                    texel[3] = coverage[column];
                }
            }
            m_Changed = true;
        }
        return &m_Rasters.emplace(key, made).first->second;
    }

    bool NativeFont::place(std::uint32_t width, std::uint32_t height, std::uint16_t& x, std::uint16_t& y)
    {
        const std::uint32_t wide = width + Padding;
        const std::uint32_t high = height + Padding;
        if (wide > MostImage || high > MostImage)
        {
            return false;
        }
        for (;;)
        {
            if (m_PenX + wide > m_Extent)
            {
                m_ShelfTop += m_ShelfHeight;
                m_PenX = Padding;
                m_ShelfHeight = 0;
            }
            if (m_ShelfTop + high <= m_Extent)
            {
                x = static_cast<std::uint16_t>(m_PenX);
                y = static_cast<std::uint16_t>(m_ShelfTop);
                m_PenX += wide;
                m_ShelfHeight = std::max(m_ShelfHeight, high);
                return true;
            }
            // Full: twice as large, its glyphs where they were; once as large as it gets,
            // empty, the glyphs rasterized again as they are next laid out.
            if (m_Extent < MostImage)
            {
                const std::uint32_t was = m_Extent;
                const std::vector<std::uint8_t> kept = std::move(m_Texels);
                const std::uint32_t pen = m_PenX;
                const std::uint32_t shelf = m_ShelfTop;
                const std::uint32_t shelfHeight = m_ShelfHeight;
                clearImage(was * 2);
                for (std::uint32_t row = 0; row < was; row++)
                {
                    std::memcpy(m_Texels.data() + std::size_t{ row } * m_Extent * 4, kept.data() + std::size_t{ row } * was * 4, std::size_t{ was } * 4);
                }
                // The shelf goes on across the wider image.
                m_PenX = pen;
                m_ShelfTop = shelf;
                m_ShelfHeight = shelfHeight;
                continue;
            }
            Logger::info("text: native font image full; glyphs rasterized again");
            m_Rasters.clear();
            clearImage(m_Extent);
            m_Generation++;
        }
    }

    void NativeFont::clearImage(std::uint32_t extent)
    {
        m_Extent = extent;
        // White, its coverage in alpha.
        m_Texels.assign(std::size_t{ extent } * extent * 4, 0xFF);
        for (std::size_t alpha = 3; alpha < m_Texels.size(); alpha += 4)
        {
            m_Texels[alpha] = 0;
        }
        m_PenX = Padding;
        m_ShelfTop = Padding;
        m_ShelfHeight = 0;
        m_Changed = true;
    }

    std::uint32_t NativeFont::image(runner::Presentation& presentation)
    {
        if (m_Image != 0 && m_ImageExtent != m_Extent)
        {
            presentation.destroyNativeImage(m_Image);
            m_Image = 0;
        }
        if (m_Image == 0)
        {
            m_Image = presentation.createNativeImage(m_Extent, m_Extent);
            if (m_Image == 0)
            {
                return 0;
            }
            m_Presentation = &presentation;
            m_ImageExtent = m_Extent;
            m_Changed = true;
        }
        if (m_Changed)
        {
            presentation.updateNativeImage(m_Image, std::as_bytes(std::span(m_Texels)), m_Extent * 4);
            m_Changed = false;
        }
        return m_Image;
    }
}
