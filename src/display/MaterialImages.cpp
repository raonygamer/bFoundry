#include <foundry/display/MaterialImages.hpp>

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
        return Resolve(image.As<const host::d3d::layout::Texture>(), image.Get(), image ? image->Active : 0);
    }

    host::render::TextureBinding MaterialImages::Bind(GPointer<const black::DrawTexture> image, std::int8_t palette)
    {
        // USA 0x1716C3 wraps positive indices before binding.
        return Resolve(image.As<const host::d3d::layout::Texture>(), image.Get(), image && image->Count && palette >= image->Count ? palette % image->Count : palette);
    }

    host::render::TextureHandle MaterialImages::BindCanvas(GPointer<const host::d3d::layout::Texture> texture)
    {
        // Menus can run for many frames without a scene list.
        EndFrame();
        return Resolve(texture, nullptr, 0).Texture;
    }

    host::render::TextureBinding MaterialImages::Resolve(GPointer<const host::d3d::layout::Texture> texture, const black::DrawTexture* image, int slot)
    {
        using host::support::HashContents;
        if (!texture)
            return {};
        const auto& header = *texture;
        if ((header.Common & 0x70000) != host::d3d::layout::Texture::TypeTexture || header.Size || (header.Format & 0xF4) != 0x20)
            return {};
        if (!image || !image->Count)
            slot = 0;
        else if (slot < 0 || slot >= image->Count || static_cast<std::size_t>(slot) >= image->Palettes.size())
            return {};
        const auto key = texture.GetAddress() | (static_cast<std::uint64_t>(slot) << 32);
        auto& entry = images[key];
        if (entry.Format != header.Format || entry.Data != header.Data)
        {
            const auto shape = host::texture::Shape::FromFormat(header.Format);
            if (!shape || shape->Width > renderer.GetCapabilities().MaxTargetSize || shape->Height > renderer.GetCapabilities().MaxTargetSize || shape->TotalBytes > MemoryWatch::PhysicalSize)
                return {};
            renderer.DestroyTexture(entry.Image);
            entry = {};
            entry.Data = header.Data;
            entry.Format = header.Format;
            entry.Shape = *shape;
        }

        if (!image && entry.Shape.Info.Encoding == host::texture::TexelEncoding::I8)
            return {};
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
                if (!image || !image->Count)
                    return {};
                const auto colors = image->Palettes[static_cast<std::size_t>(slot)];
                if (!colors || (colors->Common & 0x70000) != 0x30000 || (colors->Data & 3))
                    return {};
                const auto count = 256u >> (colors->Common >> 30);
                const auto source = Allocation(colors->Data, count * 4);
                if (source.empty())
                    return {};
                palette = { reinterpret_cast<const std::uint32_t*>(source.data()), count };
                if (watch.IsChanged(MemoryWatch::PhysicalWindow + colors->Data, source.size(), entry.Palette))
                {
                    const auto hash = HashContents(source.data(), source.size());
                    changed |= hash != entry.PaletteHash;
                    entry.PaletteHash = hash;
                }
            }
            if (watch.IsChanged(MemoryWatch::PhysicalWindow + entry.Data, bytes.size(), entry.Texels))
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
            result.Sampler.LevelBias = image && std::isfinite(image->Bias) ? image->Bias : 0.f;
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
            if (frame - item.second.Frame <= 1 && item.second.Image)
                return false;
            renderer.DestroyTexture(item.second.Image);
            return true;
        });
    }
}
