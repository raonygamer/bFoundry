#include <foundry/host/nv2a/TextureCache.hpp>

#include <foundry/host/support/ContentHash.hpp>
#include <runner/Log.hpp>

#include <algorithm>
#include <bit>
#include <optional>
#include <utility>

namespace foundry::host::nv2a
{
    namespace
    {
        /// Physical mapping base added to the contiguous palette offset.
        constexpr bjit::guest::Address PhysicalWindow = 0x80000000;
        /// Frames without a draw before an entry is evicted.
        constexpr std::uint64_t Lifetime = 600;

        /// Mixes one more value into a texture key or palette fingerprint.
        ///
        /// @param hash Hash accumulated so far.
        /// @param value Next field or palette color.
        /// @return Updated hash.
        std::uint64_t Mix(std::uint64_t hash, std::uint64_t value) noexcept
        {
            hash ^= value + 0x9E3779B97F4A7C15ull + (hash << 6) + (hash >> 2);
            return hash;
        }
    }

    std::size_t TextureCache::StageHash::operator()(const TextureStageState& stage) const noexcept
    {
        std::uint64_t hash = Mix(stage.Address, stage.Format);
        hash = Mix(hash, stage.Control1);
        hash = Mix(hash, stage.ImageRect);
        return static_cast<std::size_t>(Mix(hash, stage.Palette));
    }

    TextureCache::TextureCache(render::Renderer& hostRenderer, support::MemoryWatch& writeWatch) :
        renderer(hostRenderer),
        watch(writeWatch)
    {
    }

    TextureCache::~TextureCache()
    {
        for (const auto& [stage, entry] : entries)
        {
            if (entry.Result.Texture)
            {
                renderer.DestroyTexture(entry.Result.Texture);
            }
        }
    }

    bool TextureCache::AddProvider(TextureProvider& provider)
    {
        std::lock_guard lock(providerMutex);
        if (providerSource)
            return false;
        ++providerID;
        providerSource = &provider;
        Invalidate();
        return true;
    }

    void TextureCache::RemoveProvider(TextureProvider& provider)
    {
        std::lock_guard lock(providerMutex);
        if (providerSource == &provider)
        {
            providerSource = nullptr;
            Invalidate();
        }
    }

    void TextureCache::Invalidate() noexcept
    {
        revision.fetch_add(1, std::memory_order_release);
    }

    std::uint64_t TextureCache::Fingerprint(std::span<const std::byte> bytes, std::span<const std::uint32_t> colors) noexcept
    {
        auto hash = support::HashContents(bytes.data(), bytes.size());
        for (const auto color : colors)
            hash = Mix(hash, color);
        return hash;
    }

    std::uint64_t TextureCache::HashContents(const TextureStageState& stage, const texture::Shape& shape) const
    {
        std::span<const std::uint32_t> colors;
        if (shape.Info.Encoding == texture::TexelEncoding::I8)
        {
            colors = { bjit::guest::ToPointer<const std::uint32_t>(PhysicalWindow + (stage.Palette & ~0x3Fu)), 256u >> (stage.Palette >> 2 & 3) };
        }
        return Fingerprint({ bjit::guest::ToPointer<const std::byte>(stage.Address), shape.TotalBytes }, colors);
    }

    bool TextureCache::Supply(Entry& entry, std::uint32_t format, bool changed)
    {
        std::uint64_t current = 0;
        TextureChoice choice;
        {
            std::lock_guard lock(providerMutex);
            if (!changed && entry.Provider == providerID)
                current = entry.Override;
            entry.Provider = providerID;
            if (providerSource)
                choice = providerSource->Resolve(format, entry.ContentHash, current);
        }
        if (choice.ID == 0)
            return false;
        if (choice.ID == current)
            return true;
        if (!choice.Image)
            return false;
        const auto& image = *choice.Image;
        const auto width = image.Size.Width;
        const auto height = image.Size.Height;
        if (!width || !height || width > 16384 || height > 16384 || !image.Levels || std::cmp_greater(image.Levels, std::bit_width(std::max(width, height))))
            return false;
        const bool compressed = render::IsBlockCompressed(image.PixelFormat);
        if (compressed ? !renderer.GetCapabilities().BlockCompression : image.PixelFormat != render::Format::BGRA8)
            return false;
        const auto blocks = [compressed](std::uint32_t extent)
        {
            return compressed ? (extent + 3) / 4 : std::max(extent, 1u);
        };
        const auto pitchOf = [&](std::uint32_t level)
        {
            if (!compressed)
                return std::max(width >> level, 1u);
            return blocks(std::max(width >> level, 1u)) * (image.PixelFormat == render::Format::BC1 ? 2u : 4u);
        };
        const auto lengthOf = [&](std::uint32_t level)
        {
            return pitchOf(level) * blocks(std::max(height >> level, 1u));
        };
        std::size_t count = 0;
        for (std::uint32_t i = 0; i < image.Levels; ++i)
            count += lengthOf(i);
        if (image.Pixels.size() != count)
            return false;
        const auto texture = renderer.CreateTexture({ .Type = render::TextureType::Texture2D, .Size = image.Size, .Depth = 1, .Levels = image.Levels, .PixelFormat = image.PixelFormat });
        if (!texture)
            return false;
        auto pixels = std::span(image.Pixels);
        for (std::uint32_t i = 0; i < image.Levels; ++i)
        {
            const auto pitch = pitchOf(i);
            const auto size = lengthOf(i);
            renderer.UpdateTexture(texture, i, 0, std::as_bytes(pixels.first(size)), pitch * 4);
            pixels = pixels.subspan(size);
        }
        if (entry.Result.Texture)
            renderer.DestroyTexture(entry.Result.Texture);
        entry.Override = choice.ID;
        entry.Result = { .Texture = texture, .Type = render::TextureType::Texture2D, .Kind = shader::nv2a::TextureKind::Normalized2D, .Size = image.Size, .OverrideLevels = image.Levels };
        return true;
    }

    bool TextureCache::IsChanged(const TextureStageState& stage, const texture::Shape& shape, Entry& entry)
    {
        bool changed = watch.IsChanged(stage.Address, shape.TotalBytes, entry.Texels);
        if (shape.Info.Encoding == texture::TexelEncoding::I8)
        {
            changed |= watch.IsChanged(PhysicalWindow + (stage.Palette & ~0x3Fu), (256u >> (stage.Palette >> 2 & 3)) * 4, entry.Palette);
        }
        return changed;
    }

    void TextureCache::Upload(const TextureStageState& stage, const texture::Shape& shape, render::TextureHandle texture)
    {
        const auto* base = bjit::guest::ToPointer<const std::byte>(stage.Address);
        palette.clear();
        if (shape.Info.Encoding == texture::TexelEncoding::I8)
        {
            const auto* paletteColors = bjit::guest::ToPointer<const std::uint32_t>(PhysicalWindow + (stage.Palette & ~0x3Fu));
            palette.assign(paletteColors, paletteColors + (256u >> (stage.Palette >> 2 & 3)));
        }
        static_cast<void>(shape.Upload(renderer, texture, { base, shape.TotalBytes }, palette, decoded));
    }

    std::optional<std::uint64_t> TextureCache::FindFingerprint(const TextureStageState& stage) const noexcept
    {
        const auto entry = entries.find(stage);
        if (entry == entries.end() || !entry->second.Result.Texture)
            return std::nullopt;
        return entry->second.ContentHash;
    }

    CachedTexture TextureCache::Texture(const TextureStageState& stage, std::uint64_t frame)
    {
        auto [it, inserted] = entries.try_emplace(stage);
        Entry& entry = it->second;
        entry.UsedFrame = frame;
        if (!inserted && (entry.CheckedFrame == frame || !entry.Result.Texture))
        {
            return entry.Result;
        }
        entry.CheckedFrame = frame;
        const std::optional<texture::Shape> shape = texture::Shape::FromFormat(stage.Format, { stage.ImageRect >> 16, stage.ImageRect & 0xFFFF }, stage.Control1 >> 16);
        if (!shape)
        {
            if (inserted)
            {
                runner::LogLine("nv2a: unsupported texture format {:#x} at {:#010x}", stage.Format >> 8 & 0xFF, stage.Address);
            }
            return entry.Result;
        }
        // The contents decide, read only where the watch saw the memory change: titles
        // write what was there.
        bool changed = inserted;
        if (IsChanged(stage, *shape, entry) || inserted)
        {
            const auto hash = HashContents(stage, *shape);
            changed |= hash != entry.ContentHash;
            entry.ContentHash = hash;
        }
        const auto observed = revision.load(std::memory_order_acquire);
        if (!changed && entry.Revision == observed)
            return entry.Result;
        entry.Revision = observed;
        if (observed && shape->Type == render::TextureType::Texture2D && shape->Info.Layout != texture::TextureLayout::Linear && Supply(entry, stage.Format, changed))
            return entry.Result;
        if (entry.Override)
        {
            renderer.DestroyTexture(entry.Result.Texture);
            entry.Override = 0;
            inserted = true;
        }
        else if (!changed)
        {
            return entry.Result;
        }
        if (inserted)
        {
            entry.Result = {
                .Texture = renderer.CreateTexture(shape->Describe(renderer.GetCapabilities(), stage.Address)),
                .Type = shape->Type,
                .Kind = stage.GetKind(shape->Info.Layout == texture::TextureLayout::Linear),
                .Size = { shape->Width, shape->Height },
            };
        }
        if (entry.Result.Texture)
        {
            Upload(stage, *shape, entry.Result.Texture);
        }
        return entry.Result;
    }

    void TextureCache::Sweep(std::uint64_t frame)
    {
        std::erase_if(entries, [&](const auto& item)
        {
            const Entry& entry = item.second;
            if (frame - entry.UsedFrame < Lifetime)
            {
                return false;
            }
            if (entry.Result.Texture)
            {
                renderer.DestroyTexture(entry.Result.Texture);
            }
            return true;
        });
    }
}
