#include "DiscTexture.hpp"
#include <algorithm>
#include <bit>
#include <cstring>

namespace textures
{
    namespace
    {
        // The US disc stores each texture behind a D3DTexture header: Common, Data, Lock, Format and Size, the offset of
        // a D3DPalette header at 0x14, then the format again, the size and the name. A palette header is Common, with the
        // size code in its top two bits, and Data. Every offset counts from the texture header.
        constexpr std::uint32_t s_Common = 0x00040001;
        constexpr std::size_t s_Header = 0x64, s_NameAt = 0x44, s_NameSize = 0x20;
        constexpr std::uint32_t s_A8R8G8B8 = 0x06, s_P8 = 0x0B, s_DXT1 = 0x0C, s_DXT3 = 0x0E, s_DXT5 = 0x0F, s_A8B8G8R8 = 0x3A;
        constexpr std::size_t s_PaletteHeader = 8, s_PaletteData = 4;
        constexpr std::uint32_t s_PaletteSizeShift = 30;

        std::uint32_t word(const std::uint8_t* at)
        {
            std::uint32_t value;
            std::memcpy(&value, at, 4);
            return value;
        }

        bool blocks(std::uint32_t format)
        {
            return format == s_DXT1 || format == s_DXT3 || format == s_DXT5;
        }

        // bytes of one level as stored, 0 for a format the disc is not known to use
        std::size_t levelBytes(std::uint32_t format, std::uint32_t width, std::uint32_t height)
        {
            const std::size_t count = std::size_t(std::max(width / 4, 1u)) * std::max(height / 4, 1u);
            switch (format)
            {
            case s_DXT1:
                return count * 8;
            case s_DXT3:
            case s_DXT5:
                return count * 16;
            case s_P8:
                return std::size_t(width) * height;
            case s_A8R8G8B8:
            case s_A8B8G8R8:
                return std::size_t(width) * height * 4;
            default:
                return 0;
            }
        }

        // where texel (x, y) of a swizzled surface lies: the bits of both coordinates interleaved while both have more
        std::size_t swizzled(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height)
        {
            std::size_t result = 0;
            for (std::uint32_t bit = 1, out = 0; bit < width || bit < height; bit <<= 1)
            {
                if (bit < width)
                    result |= std::size_t((x & bit) != 0) << out++;
                if (bit < height)
                    result |= std::size_t((y & bit) != 0) << out++;
            }
            return result;
        }
    }

    std::optional<DiscTexture> discTextureAt(std::span<const std::uint8_t> container, std::size_t at)
    {
        if (at > container.size() || container.size() - at < s_Header)
            return std::nullopt;
        const auto* header = container.data() + at;
        if (word(header) != s_Common)
            return std::nullopt;
        const auto data = word(header + 4), packed = word(header + 12);
        const auto format = packed >> 8 & 0xff;
        const auto width = word(header + 0x38), height = word(header + 0x3c);
        if (word(header + 0x34) != format || !std::has_single_bit(width) || !std::has_single_bit(height) || width > 4096 || height > 4096 ||
            width != 1u << (packed >> 20 & 15) || height != 1u << (packed >> 24 & 15))
            return std::nullopt;
        const auto length = levelBytes(format, width, height);
        if (!length || data < s_Header || at + data + length > container.size())
            return std::nullopt;
        std::size_t palette = 0;
        std::uint32_t colours = 0;
        if (format == s_P8)
        {
            const auto described = word(header + 0x14);
            if (described < s_Header || at + described + s_PaletteHeader > container.size())
                return std::nullopt;
            const auto* paletteHeader = container.data() + at + described;
            const auto stored = word(paletteHeader + s_PaletteData);
            colours = std::uint32_t(DiscPalette{}.size()) >> (word(paletteHeader) >> s_PaletteSizeShift);
            if (stored < s_Header || at + stored + std::size_t(colours) * 4 > container.size())
                return std::nullopt;
            palette = at + stored;
        }
        const auto* name = reinterpret_cast<const char*>(header + s_NameAt);
        return DiscTexture{ format, width, height, packed >> 16 & 15, at + data, length, palette, colours, { name, strnlen(name, s_NameSize) } };
    }

    DiscPalette discPalette(std::span<const std::uint8_t> container, const DiscTexture& texture)
    {
        DiscPalette result{};
        const auto bytes = std::size_t(texture.Colours) * 4;
        if (texture.Palette && texture.Palette <= container.size() && bytes <= container.size() - texture.Palette)
            std::memcpy(result.data(), container.data() + texture.Palette, bytes);
        return result;
    }

    bool readDiscTexture(std::span<const std::uint8_t> container, const DiscTexture& texture, std::uint32_t levels, Image& image)
    {
        // block compressed textures are stored in rows of blocks, and their first level covers whole blocks
        if (blocks(texture.Format) && (texture.Width < 4 || texture.Height < 4))
            return false;
        const auto stored = blocks(texture.Format) ? texture.Format == s_DXT1 ? format::BC1 : texture.Format == s_DXT3 ? format::BC2
                                                                                                                       : format::BC3
                                                   : format::BGRA8;
        const auto palette = discPalette(container, texture);
        image.reset(stored, texture.Width, texture.Height);
        auto offset = texture.Data;
        const auto count = std::clamp(levels, 1u, std::max(texture.Levels, 1u));
        for (std::uint32_t level = 0; level < count; ++level)
        {
            const auto width = std::max(texture.Width >> level, 1u), height = std::max(texture.Height >> level, 1u);
            const auto length = levelBytes(texture.Format, width, height);
            if (!length || offset > container.size() || length > container.size() - offset)
                return level != 0;
            const auto* data = container.data() + offset;
            offset += length;
            auto* out = image.addLevel();
            if (blocks(texture.Format))
            {
                std::memcpy(out, data, length);
                continue;
            }
            for (std::uint32_t y = 0; y < height; ++y)
                for (std::uint32_t x = 0; x < width; ++x, out += 4)
                {
                    const auto texel = swizzled(x, y, width, height);
                    const auto* from = texture.Format == s_P8 ? reinterpret_cast<const std::uint8_t*>(&palette[data[texel]]) : data + texel * 4;
                    std::memcpy(out, from, 4);
                    if (texture.Format == s_A8B8G8R8)
                        std::swap(out[0], out[2]);
                }
        }
        return true;
    }
}
