#pragma once

#include <foundry/host/render/DrawTypes.hpp>
#include <foundry/host/texture/TextureFormat.hpp>

namespace foundry::host::render
{
    class Renderer;
}

namespace foundry::host::texture
{
    /// Storage and upload layout common to title texture headers and individual texture bindings.
    struct Shape
    {
        TextureFormatInfo Info;   ///< Supported format description.
        render::TextureType Type; ///< Renderer texture type selected by dimensionality and the cube flag.
        std::uint32_t Width;      ///< Width of the largest level in texels.
        std::uint32_t Height;     ///< Height of the largest level in texels.
        std::uint32_t Depth;      ///< Number of depth slices at the largest level.
        std::uint32_t Levels;     ///< Level count limited by the largest dimension, one for linear textures.
        std::uint32_t Faces;      ///< Six for a cube map and one for other textures.
        std::uint32_t Pitch;      ///< Linear row pitch in bytes, zero for other layouts.
        std::size_t FaceBytes;    ///< Byte extent of one mip chain including cube face alignment.
        std::size_t TotalBytes;   ///< Byte range covering every face and its padding.

        /// Compute the full layout before accessing an allocation.
        /// @param format Texture header format word.
        /// @param linearSize Explicit width and height for pitched images.
        /// @param pitch Byte stride for pitched images.
        /// @return No layout for unknown encodings or missing linear dimensions.
        FOUNDRY_API static std::optional<Shape> FromFormat(std::uint32_t format, render::Extent linearSize = {}, std::uint32_t pitch = 0) noexcept;

        /// @param features Upload formats supported by the backend.
        /// @param address Guest address for diagnostics.
        /// @return Matching device storage, preserving compressed blocks on supporting devices.
        FOUNDRY_API render::TextureDescription Describe(const render::Capabilities& features, std::uint32_t address) const noexcept;

        /// Record all faces and levels from one immutable source snapshot.
        /// @param renderer Device owning the destination.
        /// @param destination Image created from Describe on this device.
        /// @param contents Packed levels in face order.
        /// @param palette Active palette for indexed images.
        /// @param decoded Reusable scratch memory for one decoded level.
        /// @return False before recording any command if the allocation is incomplete.
        FOUNDRY_API bool Upload(render::Renderer& renderer, render::TextureHandle destination, std::span<const std::byte> contents, std::span<const std::uint32_t> palette, std::vector<std::uint32_t>& decoded) const;
    };
}
