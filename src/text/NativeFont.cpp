#include <foundry/text/NativeFont.hpp>

#include <foundry/Logger.hpp>
#include <foundry/text/UTF8.hpp>

#include <foundry/host/Presentation.hpp>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_ADVANCES_H
#include FT_TRUETYPE_TABLES_H

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <runner/package/Input.hpp>

namespace foundry::text
{
    /// Owns the native face and its FreeType library.
    struct NativeFont::Handles
    {
        FT_Library Library = nullptr; ///< FreeType context kept alive through face destruction.
        FT_Face Face = nullptr;       ///< Memory face used for glyph queries.
        std::vector<FT_Byte> Bytes;   ///< File storage referenced by the memory face.
        /// The size the face is set to, in 1/64 pixels.
        std::uint32_t Ppem = 0;

        /// Releases the face before the library, including after a partial load.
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
        /// Between glyphs on the image, so that filtering one does not reach the next.
        constexpr std::uint32_t Padding = 1;

        /// Combines character and pixel density without rounding either.
        ///
        /// @param character Unicode code point.
        /// @param ppem Size of one em in 1/64 pixel units.
        /// @return Packed key with the em size in the high word.
        std::uint64_t RasterKey(char32_t character, std::uint32_t ppem) noexcept
        {
            return std::uint64_t{ ppem } << 32 | character;
        }
    }

    std::unique_ptr<NativeFont> NativeFont::Load(const runner::package::Path& file)
    {
        auto handles = std::make_unique<Handles>();
        runner::package::Input stream(file);
        handles->Bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        if (handles->Bytes.empty() || FT_Init_FreeType(&handles->Library) != 0 || FT_New_Memory_Face(handles->Library, handles->Bytes.data(), static_cast<FT_Long>(handles->Bytes.size()), 0, &handles->Face) != 0 || !FT_IS_SCALABLE(handles->Face))
        {
            Logger::Warn("text: native font {} not loaded", file.GetName().string());
            return nullptr;
        }
        return std::unique_ptr<NativeFont>(new NativeFont(std::move(handles)));
    }

    NativeFont::NativeFont(std::unique_ptr<Handles> loaded) :
        handles(std::move(loaded))
    {
        const FT_Face face = handles->Face;
        unitsPerEm = static_cast<float>(face->units_per_EM);
        const float ascender = static_cast<float>(face->ascender);
        const float descent = static_cast<float>(-face->descender);
        line = std::max(ascender + descent, 1.f) / unitsPerEm;
        ascent = ascender / unitsPerEm;
        const auto* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(face, FT_SFNT_OS2));
        capitalHeight = (os2 && os2->sCapHeight > 0 ? static_cast<float>(os2->sCapHeight) : ascender * 0.7f) / unitsPerEm;
        ClearImage(FirstImage);
        Logger::Debug("text: native font {} {}", face->family_name ? face->family_name : "?", face->style_name ? face->style_name : "");
    }

    NativeFont::~NativeFont()
    {
        if (image != 0)
        {
            presentation->DestroyNativeImage(image);
        }
    }

    float NativeFont::Advance(char32_t character) const
    {
        if (const auto found = advances.find(character); found != advances.end())
        {
            return found->second;
        }
        FT_Fixed units = 0;
        const FT_UInt index = FT_Get_Char_Index(handles->Face, character);
        FT_Get_Advance(handles->Face, index, FT_LOAD_NO_SCALE, &units);
        const float advance = static_cast<float>(units) / unitsPerEm;
        advances.emplace(character, advance);
        return advance;
    }

    float NativeFont::Measure(std::string_view text, float size) const
    {
        // A line of size holds line ems.
        const float em = size / line;
        float width = 0.f;
        while (!text.empty())
        {
            width += Advance(NextCodePoint(text)) * em;
        }
        return width;
    }

    NativeFont::Capitals NativeFont::GetCapitals(float size) const
    {
        const float em = size / line;
        return { (ascent - capitalHeight) * em, capitalHeight * em };
    }

    void NativeFont::Layout(std::string_view text, float size, float pixels, std::vector<NativeGlyph>& glyphs)
    {
        if (pixels <= 0.f)
        {
            return;
        }
        const float em = size / line;
        const auto ppem = static_cast<std::uint32_t>(std::lround(em * pixels * 64.f));
        if (ppem < 64)
        {
            return;
        }
        // The baseline on a whole pixel.
        const float baseline = std::round(ascent * em * pixels);
        float pen = 0.f;
        while (!text.empty())
        {
            const char32_t character = NextCodePoint(text);
            if (const Raster* const glyph = GetRaster(character, ppem); glyph && glyph->Width != 0)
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
            pen += Advance(character) * em * pixels;
        }
    }

    const NativeFont::Raster* NativeFont::GetRaster(char32_t character, std::uint32_t ppem)
    {
        const std::uint64_t key = RasterKey(character, ppem);
        if (const auto found = rasters.find(key); found != rasters.end())
        {
            return &found->second;
        }
        const FT_Face face = handles->Face;
        if (handles->Ppem != ppem)
        {
            if (FT_Set_Char_Size(face, 0, static_cast<FT_F26Dot6>(ppem), 72, 72) != 0)
            {
                return nullptr;
            }
            handles->Ppem = ppem;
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
            if (!Place(bitmap.width, bitmap.rows, x, y))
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
                std::uint8_t* texel = texels.data() + (std::size_t{ y + row } * extent + x) * 4;
                for (std::uint32_t column = 0; column < bitmap.width; column++, texel += 4)
                {
                    texel[3] = coverage[column];
                }
            }
            revision++;
            changed = true;
        }
        return &rasters.emplace(key, made).first->second;
    }

    bool NativeFont::Place(std::uint32_t width, std::uint32_t height, std::uint16_t& x, std::uint16_t& y)
    {
        const std::uint32_t wide = width + Padding;
        const std::uint32_t high = height + Padding;
        if (wide > MostImage || high > MostImage)
        {
            return false;
        }
        for (;;)
        {
            if (penX + wide > extent)
            {
                shelfTop += shelfHeight;
                penX = Padding;
                shelfHeight = 0;
            }
            if (shelfTop + high <= extent)
            {
                x = static_cast<std::uint16_t>(penX);
                y = static_cast<std::uint16_t>(shelfTop);
                penX += wide;
                shelfHeight = std::max(shelfHeight, high);
                return true;
            }
            // Full: twice as large, its glyphs where they were; once as large as it gets,
            // empty, the glyphs rasterized again as they are next laid out.
            if (extent < MostImage)
            {
                const std::uint32_t was = extent;
                const std::vector<std::uint8_t> kept = std::move(texels);
                const std::uint32_t pen = penX;
                const std::uint32_t shelf = shelfTop;
                const std::uint32_t savedShelfHeight = shelfHeight;
                ClearImage(was * 2);
                for (std::uint32_t row = 0; row < was; row++)
                {
                    std::memcpy(texels.data() + std::size_t{ row } * extent * 4, kept.data() + std::size_t{ row } * was * 4, std::size_t{ was } * 4);
                }
                // The shelf goes on across the wider image.
                penX = pen;
                shelfTop = shelf;
                shelfHeight = savedShelfHeight;
                continue;
            }
            Logger::Debug("text: native font image full; glyphs rasterized again");
            rasters.clear();
            ClearImage(extent);
            generation++;
        }
    }

    void NativeFont::ClearImage(std::uint32_t side)
    {
        extent = side;
        // White, its coverage in alpha.
        texels.assign(std::size_t{ side } * side * 4, 0xFF);
        for (std::size_t alpha = 3; alpha < texels.size(); alpha += 4)
        {
            texels[alpha] = 0;
        }
        penX = Padding;
        shelfTop = Padding;
        shelfHeight = 0;
        revision++;
        changed = true;
    }

    std::uint32_t NativeFont::Image(foundry::host::Presentation& display)
    {
        if (image != 0 && imageExtent != extent)
        {
            display.DestroyNativeImage(image);
            image = 0;
        }
        if (image == 0)
        {
            image = display.CreateNativeImage(extent, extent);
            if (image == 0)
            {
                return 0;
            }
            presentation = &display;
            imageExtent = extent;
            changed = true;
        }
        if (changed)
        {
            display.UpdateNativeImage(image, std::as_bytes(std::span(texels)), extent * 4);
            changed = false;
        }
        return image;
    }
}
