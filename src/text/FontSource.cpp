#include <foundry/text/FontSource.hpp>

#include <foundry/host/texture/TextureFormat.hpp>

#include <bjit/guest/Memory.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace foundry::text
{
    namespace
    {
        /// The NV2A's DXT3 color format.
        constexpr std::uint32_t DXT3Format = 0x0E;
        /// Where the kernel maps physical memory, which textures' data addresses are in.
        constexpr bjit::guest::Address PhysicalWindow = 0x80000000;

        static_assert(sizeof(BitmapPixel) == sizeof(std::uint32_t));

        /// Identifies bitmap symbols such as degree marks, superscripts, box corners, arrows and the heart.
        ///
        /// @param code Character identifier from the glyph table.
        /// @return True to preserve the original pixels during outline reconstruction.
        bool Artwork(std::uint16_t code)
        {
            switch (code)
            {
            case 0x00B0:
            case 0x00B2:
            case 0x00B3:
            case 0x00B9:
            case 0x250C:
            case 0x2510:
            case 0x2514:
            case 0x2518:
            case 0x25B2:
            case 0x25BA:
            case 0x25BC:
            case 0x25C4:
            case 0x2665:
                return true;
            default:
                return false;
            }
        }

        /// Selects candidates for adjusted spacing.
        ///
        /// @param code Character identifier from the glyph table.
        /// @return True for supported Latin, Greek or Cyrillic letters.
        bool IsLetter(std::uint16_t code)
        {
            return (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') || code == 0xAA || code == 0xB5 || code == 0xBA ||
                   (code >= 0xC0 && code <= 0x24F && code != 0xD7 && code != 0xF7) || (code >= 0x370 && code <= 0x3FF && code != 0x37E && code != 0x387) ||
                   (code >= 0x400 && code <= 0x481) || (code >= 0x48A && code <= 0x52F);
        }

        /// Checks that a font metric is usable.
        ///
        /// @param value Metric read from guest memory.
        /// @return False for a NaN or infinity.
        bool IsFinite(float value)
        {
            return std::isfinite(value);
        }
    }

    std::optional<FontSource> FontSource::Capture(const black::Font& font)
    {
        if (!font.Material || !font.Last)
        {
            return std::nullopt;
        }
        const foundry::host::d3d::layout::Texture texture = *font.Material;
        const int width = 1 << (texture.Format >> 20 & 15);
        const int height = 1 << (texture.Format >> 24 & 15);
        if ((texture.Common & 0x70000) != foundry::host::d3d::layout::Texture::TypeTexture || (texture.Format >> 8 & 0xFF) != DXT3Format || texture.Data == 0 ||
            width < 4 || height < 4 || width > 256 || height > 256)
        {
            return std::nullopt;
        }
        for (const float value : { font.ScaleX, font.ScaleY, font.LineSpacing, font.Spacing })
        {
            if (!IsFinite(value) || value <= 0 || value > 64)
            {
                return std::nullopt;
            }
        }
        FontSource source;
        source.Width = width;
        source.Height = height;
        source.Texels = texture.Data;
        source.TableEnd = font.Last;
        source.ScaleX = font.ScaleX;
        source.ScaleY = font.ScaleY;
        source.Spacing = font.Spacing;
        source.LineSpacing = font.LineSpacing;
        // A DXT3 block holds 16 texels in 16 bytes.
        source.blocks.resize(static_cast<std::size_t>(width) * height);
        std::memcpy(source.blocks.data(), bjit::guest::ToPointer<const std::byte>(PhysicalWindow | texture.Data), source.blocks.size());
        for (std::uint32_t bucket = 0; bucket < font.Buckets.size(); ++bucket)
        {
            const GPointer<const black::FontGlyph> first = font.Buckets[bucket];
            if (!first || first.GetAddress() >= font.Last.GetAddress())
            {
                continue;
            }
            const std::uint32_t count = std::min<std::uint32_t>(256, (font.Last.GetAddress() - first.GetAddress()) / sizeof(black::FontGlyph));
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const GPointer<const black::FontGlyph> address = first + i;
                const black::FontGlyph g = *address;
                if ((g.Code & 127) != bucket)
                {
                    break;
                }
                if (!IsFinite(g.Left) || !IsFinite(g.Advance) || !IsFinite(g.Top) || std::abs(g.Left) > 1 || g.Advance < 0 || g.Advance > 1 || std::abs(g.Top) > 1)
                {
                    continue;
                }
                GlyphCell cell = {};
                if (g.Code != 32 && g.Code != 160)
                {
                    if (!IsFinite(g.U) || !IsFinite(g.V) || !IsFinite(g.Width) || !IsFinite(g.Height) || g.U < 0 || g.V < 0 || g.Width <= 0 || g.Height <= 0 || g.U + g.Width > 1 || g.V + g.Height > 1)
                    {
                        continue;
                    }
                    cell = { static_cast<int>(std::lround(g.U * width)), static_cast<int>(std::lround(g.V * height)), static_cast<int>(std::lround(g.Width * width)), static_cast<int>(std::lround(g.Height * height)) };
                    if (cell.W <= 0 || cell.H <= 0 || cell.X + cell.W > width || cell.Y + cell.H > height)
                    {
                        continue;
                    }
                }
                if (cell.W != 0 && IsLetter(g.Code))
                {
                    source.Letters.emplace(cell, LetterTarget{ address.As<black::FontGlyph>(), first, g.Code, g.Left, g.Advance });
                }
                source.Glyphs.try_emplace(g.Code, BitmapGlyph{ cell, g.Left, g.Top, g.Advance, Artwork(g.Code) });
            }
        }
        if (source.Glyphs.empty())
        {
            return std::nullopt;
        }
        return source;
    }

    void FontSource::DecodePixels()
    {
        if (Pixels.empty() && !blocks.empty())
        {
            const std::optional<foundry::host::texture::TextureFormatInfo> info = foundry::host::texture::GetTextureFormatInfo(DXT3Format);
            std::vector<std::uint32_t> texels;
            if (info)
            {
                foundry::host::texture::DecodeLevel(*info, blocks, static_cast<std::uint32_t>(Width), static_cast<std::uint32_t>(Height), 1, 0, {}, texels);
            }
            // Blue first, as BitmapPixel is.
            Pixels.resize(texels.size());
            std::memcpy(Pixels.data(), texels.data(), texels.size() * sizeof(std::uint32_t));
        }
        std::vector<std::byte>().swap(blocks);
    }
}
