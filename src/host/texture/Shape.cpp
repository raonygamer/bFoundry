#include <foundry/host/texture/Shape.hpp>

#include <foundry/host/render/Renderer.hpp>

#include <algorithm>
#include <bit>

namespace foundry::host::texture
{
    namespace
    {
        /// Byte alignment of the start of each cube face.
        constexpr std::size_t CubeFaceAlignment = 128;
    }

    std::optional<Shape> Shape::FromFormat(std::uint32_t format, render::Extent linearSize, std::uint32_t pitch) noexcept
    {
        const std::optional<TextureFormatInfo> info = GetTextureFormatInfo(format >> 8 & 0xFF);
        if (!info)
        {
            return std::nullopt;
        }
        const bool cube = format & 0x4;
        const std::uint32_t dimensions = format >> 4 & 0xF;
        auto type = render::TextureType::Texture2D;
        if (cube)
            type = render::TextureType::Cube;
        else if (dimensions == 3)
            type = render::TextureType::Volume;
        Shape shape = {
            .Info = *info,
            .Type = type,
            .Width = 1u << (format >> 20 & 0xF),
            .Height = 1u << (format >> 24 & 0xF),
            .Depth = dimensions == 3 ? 1u << (format >> 28 & 0xF) : 1u,
            .Levels = std::max(format >> 16 & 0xF, 1u),
            .Faces = cube ? 6u : 1u,
            .Pitch = 0,
            .FaceBytes = 0,
            .TotalBytes = 0,
        };
        if (info->Layout == TextureLayout::Linear)
        {
            shape.Width = linearSize.Width;
            shape.Height = linearSize.Height;
            shape.Levels = 1;
            shape.Pitch = pitch;
            if (shape.Type != render::TextureType::Texture2D || shape.Width == 0 || shape.Height == 0 || shape.Pitch < LevelBytes(*info, shape.Width, 1, 1))
            {
                return std::nullopt;
            }
            shape.FaceBytes = std::size_t{ shape.Pitch } * shape.Height;
            shape.TotalBytes = shape.FaceBytes;
            return shape;
        }
        // Levels stop at 1 by 1.
        const std::uint32_t largest = std::max({ shape.Width, shape.Height, shape.Depth });
        shape.Levels = std::min(shape.Levels, static_cast<std::uint32_t>(std::bit_width(largest)));
        for (std::uint32_t level = 0; level < shape.Levels; level++)
        {
            shape.FaceBytes += LevelBytes(*info, std::max(shape.Width >> level, 1u), std::max(shape.Height >> level, 1u), std::max(shape.Depth >> level, 1u));
        }
        if (cube)
        {
            shape.FaceBytes = (shape.FaceBytes + CubeFaceAlignment - 1) / CubeFaceAlignment * CubeFaceAlignment;
        }
        shape.TotalBytes = shape.FaceBytes * shape.Faces;
        return shape;
    }

    render::TextureDescription Shape::Describe(const render::Capabilities& features, std::uint32_t address) const noexcept
    {
        auto format = render::Format::BGRA8;
        if (Info.Layout == TextureLayout::Compressed && features.BlockCompression)
        {
            if (Info.Encoding == TexelEncoding::DXT1)
                format = render::Format::BC1;
            else
                format = Info.Encoding == TexelEncoding::DXT3 ? render::Format::BC2 : render::Format::BC3;
        }
        return { .Type = Type, .Size = { Width, Height }, .Depth = Depth, .Levels = Levels, .PixelFormat = format, .TitleAddress = address };
    }

    bool Shape::Upload(render::Renderer& renderer, render::TextureHandle destination, std::span<const std::byte> contents, std::span<const std::uint32_t> palette, std::vector<std::uint32_t>& decoded) const
    {
        if (!destination || contents.size() < TotalBytes)
            return false;
        // Linear A8R8G8B8 is already BGRA in memory. The recorder snapshots the pitched rows directly.
        if (Info.Layout == TextureLayout::Linear && Info.Encoding == TexelEncoding::A8R8G8B8 && Pitch % sizeof(std::uint32_t) == 0)
        {
            renderer.UpdateTexture(destination, 0, 0, contents.first(TotalBytes), Pitch);
            return true;
        }
        const bool passThrough = Info.Layout == TextureLayout::Compressed && renderer.GetCapabilities().BlockCompression;
        for (std::uint32_t face = 0; face < Faces; face++)
        {
            std::size_t offset = face * FaceBytes;
            for (std::uint32_t level = 0; level < Levels; level++)
            {
                const std::uint32_t width = std::max(Width >> level, 1u);
                const std::uint32_t height = std::max(Height >> level, 1u);
                const std::uint32_t depth = std::max(Depth >> level, 1u);
                const std::size_t bytes = Info.Layout == TextureLayout::Linear ? FaceBytes : LevelBytes(Info, width, height, depth);
                const std::span<const std::byte> source(contents.data() + offset, bytes);
                if (passThrough)
                {
                    renderer.UpdateTexture(destination, level, face, source, (width + 3) / 4 * Info.Bytes);
                }
                else
                {
                    DecodeLevel(Info, source, width, height, depth, Pitch, palette, decoded);
                    renderer.UpdateTexture(destination, level, face, std::as_bytes(std::span(decoded)), width * 4);
                }
                offset += bytes;
            }
        }
        return true;
    }

}
