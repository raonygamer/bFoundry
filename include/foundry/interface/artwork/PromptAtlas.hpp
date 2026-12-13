#pragma once

#include <foundry/Export.hpp>

#include <foundry/interface/artwork/ArtworkIndex.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string_view>
#include <vector>

namespace foundry::interface
{
    // A rectangle of a texture, from 0 to 1 across and down it.
    struct SpriteRect
    {
        float Left, Top, Right, Bottom;
    };

    // A texture's header, as the XDK's Direct3D lays a D3DTexture out.
    struct TextureHeader
    {
        std::uint32_t Common;
        // The physical address of the pixels.
        std::uint32_t Data;
        std::uint32_t Lock;
        std::uint32_t Format;
        std::uint32_t Size;
    };

    // The prompts' artwork, the keyboard's keys and the controllers' buttons, as one texture
    // the game draws: a grid of cells, each image white, its mask as its alpha. Text shows an
    // image as a character of Unicode's private use area, First and on, in the image's order.
    // Read before the title runs; its texture made in the console's memory as the title first
    // asks for it, on the title's thread.
    class FOUNDRY_API PromptAtlas
    {
    public:
        static constexpr std::uint32_t Grid = 16;
        static constexpr std::uint32_t Cell = 64;
        static constexpr std::uint32_t Side = Grid * Cell;
        static constexpr char16_t First = 0xE000;
        static constexpr std::uint32_t Count = static_cast<std::uint32_t>(ArtworkEntries.size());
        static_assert(Count <= Grid * Grid);

        // Reads the images from prompts/icons.bin in assets; where it is missing or damaged,
        // there is no artwork.
        explicit PromptAtlas(const std::filesystem::path& assets)
        {
            Load(assets);
        }

        PromptAtlas(const PromptAtlas&) = delete;
        PromptAtlas& operator=(const PromptAtlas&) = delete;

        bool IsLoaded() const noexcept
        {
            return !pixels.empty() || texture;
        }

        // The image named name, as 1 plus its index, or 0.
        std::uint32_t Find(std::string_view name) const noexcept;

        // The character that shows the image named name in text, as UTF-8, or empty.
        std::string_view Character(std::string_view name) const noexcept;

        // The texture, made on the first call: null where the artwork is not loaded or the
        // console's memory has no room. On the title's thread.
        GPointer<TextureHeader> Texture();

        // Has listener called with the texture's data, its texels' physical address, as the
        // texture is made, on the title's thread; at once where it is made already. Before
        // the title runs, or on the title's thread; listener outlives the atlas's use.
        void WhenMade(std::function<void(std::uint32_t data)> listener);

        // The images over the same grid, laid out row by row, white with their masks as
        // alpha: FilteredSide texels square, then each smaller level down to 1 by 1, the first
        // three from the artwork's own masks of 128, 64 and 32 pixels, the rest averaged from
        // the one before. Empty where the artwork is not loaded.
        static constexpr std::uint32_t FilteredSide = Grid * 128;
        static constexpr std::uint32_t FilteredLevels = 12;
        std::vector<std::uint32_t> GetFilteredLevels() const;

        // Where the opaque part of the image at index is in the texture.
        const SpriteRect& Ink(std::uint32_t index) const noexcept
        {
            return ink[index];
        }

    private:
        bool Load(const std::filesystem::path& assets);

        std::mutex mutex;
        // The texture's pixels until it is made, swizzled as the console's textures are.
        std::vector<std::uint32_t> pixels;
        // The artwork's file, for its other sizes.
        std::vector<std::uint8_t> data;
        std::function<void(std::uint32_t)> made;
        GPointer<TextureHeader> texture;
        bool failed = false;
        std::array<SpriteRect, Count> ink = {};
    };
}
