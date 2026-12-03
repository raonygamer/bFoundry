#pragma once
#include "Image.hpp"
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
        std::size_t Palette;                         // 0 without one
        std::string_view Name;                       // into the container
    };

    // the texture whose header starts at this offset, if one does and its level 0 lies inside the container
    std::optional<DiscTexture> discTextureAt(std::span<const std::uint8_t> container, std::size_t at);

    // Up to `levels` of the stored levels that lie inside the container. Block compressed data is copied as it is; the
    // other formats become BGRA8. False for a texture that cannot be drawn.
    bool readDiscTexture(std::span<const std::uint8_t> container, const DiscTexture& texture, std::uint32_t levels, Image& image);
}
