#include <foundry/display/MaterialImages.hpp>

#include <foundry/host/d3d/SurfaceShape.hpp>
#include <foundry/host/support/ContentHash.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::display
{
    namespace
    {
        using host::support::MemoryWatch;

        /// @param offset Resource base in contiguous memory.
        /// @param size Bytes to consume before returning to the title.
        /// @return Complete allocation or an empty range on overflow.
        std::span<const std::byte> Allocation(std::uint32_t offset, std::size_t size) noexcept
        {
            if (offset >= MemoryWatch::PhysicalSize || size > MemoryWatch::PhysicalSize - offset)
                return {};
            return { bjit::guest::ToPointer<const std::byte>(MemoryWatch::PhysicalWindow + offset), size };
        }
    }

    MaterialImages::MaterialImages(host::render::Renderer& recorder, host::support::MemoryWatch& tracker) noexcept :
        filters(recorder),
        renderer(recorder),
        watch(tracker)
    {
    }

    MaterialImages::~MaterialImages()
    {
        for (auto& [address, entry] : images)
            renderer.DestroyTexture(entry.Image);
    }

    host::render::TextureBinding MaterialImages::Bind(GPointer<const black::DrawTexture> image)
    {
        if (!image || (image->Count && image->Active >= image->Count))
            return {};
        return Bind(image, image->Active);
    }

    host::render::TextureBinding MaterialImages::Bind(GPointer<const black::DrawTexture> image, std::int8_t palette)
    {
        if (!image)
            return {};
        black::DrawPalette colors = {};
        if (image->Count)
        {
            // USA 0x1716C3 wraps positive indices before binding.
            if (palette < 0)
                return {};
            const auto slot = static_cast<std::size_t>(palette % image->Count);
            if (slot >= image->Palettes.size())
                return {};
            if (const auto selected = image->Palettes[slot])
                colors = *selected;
        }
        return Resolve(image.As<const host::d3d::layout::Texture>(), colors, image->Bias);
    }

    void MaterialImages::SelectPalette(std::uint32_t stage, GPointer<const black::DrawPalette> palette) noexcept
    {
        if (stage < palettes.size())
            palettes[stage] = palette ? *palette : black::DrawPalette{};
    }

    host::render::CanvasMaterial MaterialImages::ResolveCanvas(GPointer<const host::d3d::layout::Texture> texture)
    {
        if (texture)
        {
            const auto material = filters.Resolve(texture->Data);
            if (material.Texture)
                return material;
        }
        return { BindCanvas(texture), {} };
    }

    host::render::TextureHandle MaterialImages::BindCanvas(GPointer<const host::d3d::layout::Texture> texture, std::uint32_t stage)
    {
        // Menus can run for many frames without a scene list.
        EndFrame();
        if (stage >= palettes.size())
            return {};
        return Resolve(texture, palettes[stage], 0.f).Texture;
    }

    host::render::TextureBinding MaterialImages::Resolve(GPointer<const host::d3d::layout::Texture> texture, black::DrawPalette colors, float bias)
    {
        using host::support::HashContents;
        if (!texture)
            return {};
        const auto& header = *texture;
        if ((header.Common & 0x70000) != host::d3d::layout::Texture::TypeTexture || (header.Format & 0xF4) != 0x20)
            return {};
        // The indexed format at 0x0B samples the selected allocation. Refcounts do
        // not change the pixels. Different lengths at one offset are distinct palettes.
        std::uint64_t key = texture.GetAddress();
        if (((header.Format >> 8) & 0xFF) == 0x0B)
        {
            if ((colors.Common & 0x70000) != 0x30000 || (colors.Data & 3) || colors.Data >= MemoryWatch::PhysicalSize)
                return {};
            key |= std::uint64_t{ colors.Data | (colors.Common & 0xC0000000) } << 32;
        }
        auto& entry = images[key];
        if (entry.Format != header.Format || entry.Size != header.Size || entry.Data != header.Data)
        {
            const auto linear = host::d3d::SurfaceShape::Linear(header.Size);
            const auto shape = host::texture::Shape::FromFormat(header.Format, { linear.Width, linear.Height }, linear.Pitch);
            if (!shape || (header.Size && shape->Info.Layout != host::texture::TextureLayout::Linear) || shape->Width > renderer.GetCapabilities().MaxTargetSize || shape->Height > renderer.GetCapabilities().MaxTargetSize || shape->TotalBytes > MemoryWatch::PhysicalSize)
                return {};
            renderer.DestroyTexture(entry.Image);
            entry = {};
            entry.Data = header.Data;
            entry.Format = header.Format;
            entry.Size = header.Size;
            entry.Shape = *shape;
        }

        const auto frame = renderer.GetFrameIndex();
        if (!entry.Image || entry.Frame != frame)
        {
            const auto bytes = Allocation(entry.Data, entry.Shape.TotalBytes);
            if (bytes.empty())
                return {};
            std::span<const std::uint32_t> palette;
            bool changed = !entry.Image;
            if (entry.Shape.Info.Encoding == host::texture::TexelEncoding::I8)
            {
                const auto count = 256u >> (colors.Common >> 30);
                const auto source = Allocation(colors.Data, count * 4);
                if (source.empty())
                    return {};
                palette = { reinterpret_cast<const std::uint32_t*>(source.data()), count };
                if (watch.IsChanged(MemoryWatch::PhysicalWindow + colors.Data, source.size(), entry.Palette))
                {
                    const auto hash = HashContents(source.data(), source.size());
                    changed |= hash != entry.PaletteHash;
                    entry.PaletteHash = hash;
                }
            }
            // Streaming surfaces are already in upload order. Avoid a second full read after a tracked write.
            const bool touched = watch.IsChanged(MemoryWatch::PhysicalWindow + entry.Data, bytes.size(), entry.Texels);
            if (watch.IsTracking() && entry.Shape.Pitch)
                changed |= touched;
            else if (touched)
            {
                const auto hash = HashContents(bytes.data(), bytes.size());
                changed |= hash != entry.Hash;
                entry.Hash = hash;
            }
            if (changed)
            {
                if (!entry.Image)
                    entry.Image = renderer.CreateTexture(entry.Shape.Describe(renderer.GetCapabilities(), MemoryWatch::PhysicalWindow + entry.Data));
                if (!entry.Shape.Upload(renderer, entry.Image, bytes, palette, scratch))
                    return {};
            }
            entry.Frame = frame;
        }
        host::render::TextureBinding result;
        result.Texture = entry.Image;
        if (entry.Shape.Levels > 1)
        {
            result.Sampler.Mipmap = host::render::MipmapMode::Linear;
            result.Sampler.LevelBias = std::isfinite(bias) ? bias : 0.f;
        }
        return result;
    }

    void MaterialImages::EndFrame()
    {
        const auto frame = renderer.GetFrameIndex();
        if (collected == frame)
            return;
        collected = frame;
        std::erase_if(images, [&](const auto& item)
        {
            // BLACK alternates its two linear film surfaces. Keep both resident across the intervening frame.
            const auto age = item.second.Shape.Pitch ? 2u : 1u;
            if (frame - item.second.Frame <= age && item.second.Image)
                return false;
            renderer.DestroyTexture(item.second.Image);
            return true;
        });
    }
}
