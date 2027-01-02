#pragma once

#include <foundry/black/DrawTexture.hpp>
#include <foundry/display/CanvasFilters.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/support/MemoryWatch.hpp>
#include <foundry/host/texture/Shape.hpp>

#include <unordered_map>

namespace foundry::display
{
    /// Device images owned by a title display list. Title addresses are keys only between frames.
    class FOUNDRY_API MaterialImages
    {
    public:
        /// @param recorder Renderer receiving texture uploads before the first draw using them.
        /// @param tracker Shared physical-memory write observations.
        MaterialImages(host::render::Renderer& recorder, host::support::MemoryWatch& tracker) noexcept;
        /// Schedule retirement of all remaining device images.
        ~MaterialImages();
        MaterialImages(const MaterialImages&) = delete;
        MaterialImages& operator=(const MaterialImages&) = delete;

        /// @return Canvas overrides shared by the title and the overlay recorder.
        CanvasFilters& GetFilters() noexcept
        {
            return filters;
        }

        /// @param texture Title texture selected by a 2D batch.
        /// @return Filtered material if registered, otherwise the ordinary title bitmap.
        host::render::CanvasMaterial ResolveCanvas(GPointer<const host::d3d::layout::Texture> texture);

        /// Resolve an immutable texture from a material during list preparation.
        /// @param image Title texture valid for this list.
        /// @return Resident binding or an empty texture for an unrecognized allocation.
        host::render::TextureBinding Bind(GPointer<const black::DrawTexture> image);
        /// Resolve a material's palette without changing the texture shared by other draws.
        /// @param image Title texture valid for this list.
        /// @param palette Material selection, wrapped at the available palette count.
        /// @return Resident binding or an empty texture for an invalid selection.
        host::render::TextureBinding Bind(GPointer<const black::DrawTexture> image, std::int8_t palette);
        /// Copy the physical palette descriptor selected by a raw title draw.
        /// @param stage Sampler index supplied by the title.
        /// @param palette Descriptor to copy or null to remove the binding.
        void SelectPalette(std::uint32_t stage, GPointer<const black::DrawPalette> palette) noexcept;
        /// Resolve a canvas resource without reading beyond its header.
        /// @param texture A bitmap font, prompt atlas or image in title memory.
        /// @param stage Sampler providing the palette for an indexed image.
        /// @return Shared resident texture, or an empty handle for unsupported images.
        host::render::TextureHandle BindCanvas(GPointer<const host::d3d::layout::Texture> texture, std::uint32_t stage = 0);
        /// Retire images outside the recent working set after finishing the list.
        void EndFrame();

    private:
        /// @param texture Title texture header.
        /// @param colors Palette descriptor, ignored for direct colour.
        /// @param bias Mip level adjustment for scene materials.
        /// @return Device binding for this image and palette pair.
        host::render::TextureBinding Resolve(GPointer<const host::d3d::layout::Texture> texture, black::DrawPalette colors, float bias);

        /// One physical allocation, including independent palette changes.
        struct Entry
        {
            std::uint32_t Format = 0;                       ///< Shape and encoding.
            std::uint32_t Size = 0;                         ///< Packed extent and pitch for linear images.
            std::uint32_t Data = 0;                         ///< Physical byte offset.
            host::texture::Shape Shape = {};                ///< Mip layout computed on allocation.
            host::render::TextureHandle Image;              ///< Current device storage.
            host::support::MemoryWatch::RangeState Texels;  ///< Image write generations.
            host::support::MemoryWatch::RangeState Palette; ///< Palette write generations.
            std::uint64_t Hash = 0;                         ///< Pixel fingerprint used when tracking is unavailable.
            std::uint64_t PaletteHash = 0;                  ///< Palette fingerprint.
            std::uint64_t Frame = 0;                        ///< Last frame that used this allocation.
        };

        CanvasFilters filters;                           ///< Material programs and immutable replacement images.
        host::render::Renderer& renderer;                ///< Owner of the recording stream.
        host::support::MemoryWatch& watch;               ///< Shared across title resource types.
        std::array<black::DrawPalette, 4> palettes = {}; ///< Raw draw selections, independent of scene materials.
        std::uint64_t collected = ~std::uint64_t{ 0 };   ///< Last frame whose unused textures were retired.
        std::unordered_map<std::uint64_t, Entry> images; ///< Resident material records.
        std::vector<std::uint32_t> scratch;              ///< Reused only for formats the backend cannot sample directly.
    };
}
