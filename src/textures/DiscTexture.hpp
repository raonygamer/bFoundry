#pragma once
#include "Image.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace textures
{
    // A texture as a container on the US disc stores it. Offsets are into the container.
    struct DiscTexture
    {
        std::uint32_t Format, Width, Height, Levels; // Format is an Xbox D3DFORMAT
        std::size_t Data, DataBytes;                 // DataBytes of level 0
        std::size_t Palette;                         // its first colour, 0 without one
        std::uint32_t Colours;                       // how many the palette holds
        std::string_view Name;                       // into the container
    };

    // the texture whose header starts at this offset, if one does and its level 0 lies inside the container
    std::optional<DiscTexture> discTextureAt(std::span<const std::uint8_t> container, std::size_t at);

    using DiscPalette = std::array<std::uint32_t, 256>;

    // the palette as the renderer sees it, black past the colours the texture has
    DiscPalette discPalette(std::span<const std::uint8_t> container, const DiscTexture& texture);

    // Up to `levels` of the stored levels that lie inside the container. Block compressed data is copied as it is; the
    // other formats become BGRA8. False for a texture that cannot be drawn.
    bool readDiscTexture(std::span<const std::uint8_t> container, const DiscTexture& texture, std::uint32_t levels, Image& image);
}
