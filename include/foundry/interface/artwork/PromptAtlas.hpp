#pragma once

#include <runner/package/Path.hpp>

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
    /// A rectangle of a texture, from 0 to 1 across and down it.
    struct SpriteRect
    {
        float Left, ///< Minimum horizontal texture coordinate.
            Top,    ///< Minimum vertical texture coordinate.
            Right,  ///< Maximum horizontal texture coordinate.
            Bottom; ///< Maximum vertical texture coordinate.
    };

    /// A texture's header, as the XDK's Direct3D lays a D3DTexture out.
    struct TextureHeader
    {
        std::uint32_t Common; ///< Resource type and reference count for the title.
        /// The physical address of the pixels.
        std::uint32_t Data;
        std::uint32_t Lock;   ///< XDK lock word initialized to zero.
        std::uint32_t Format; ///< Encoded format, size exponents, mip count and DMA context.
        std::uint32_t Size;   ///< Explicit size word unused by this swizzled texture.
    };

    /// The prompts' artwork, the keyboard's keys and the controllers' buttons, as one texture the game draws: a
    /// grid of cells, each image white, its mask as its alpha. Text shows an image as a character of Unicode's
    /// private use area, First and on, in the image's order. Read before the title runs; its texture made in the
    /// console's memory as the title first asks for it, on the title's thread.
    class FOUNDRY_API PromptAtlas
    {
    public:
        static constexpr std::uint32_t Grid = 16;          ///< Number of icon cells across or down the grid.
        static constexpr std::uint32_t Cell = 64;          ///< Edge length of a cell in the guest texture, in texels.
        static constexpr std::uint32_t Side = Grid * Cell; ///< Edge length of the square guest texture, in texels.
        static constexpr char16_t First = 0xE000;          ///< First private-use code unit reserved for an inline prompt.
        /// Number of assigned grid cells.
        static constexpr std::uint32_t Count = static_cast<std::uint32_t>(ArtworkEntries.size());
        static_assert(Count <= Grid * Grid);

        /// Reads the artwork before the title runs, leaving an unloaded atlas on missing or damaged data.
        ///
        /// @param assets Assets directory containing prompts/icons.bin.
        explicit PromptAtlas(const runner::package::Path& assets)
        {
            Load(assets);
        }

        /// Keeps the texture, source masks and creation callback under one owner.
        PromptAtlas(const PromptAtlas&) = delete;
        /// Keeps the texture, source masks and creation callback under one owner.
        PromptAtlas& operator=(const PromptAtlas&) = delete;

        /// Checks for decoded pixels or an existing guest texture.
        ///
        /// @return True if the source masks loaded, even if guest texture allocation later failed.
        bool IsLoaded() const noexcept
        {
            return !pixels.empty() || texture;
        }

        /// Looks up an exact artwork key.
        ///
        /// @param name Case-sensitive entry name.
        /// @return One plus the image index, or zero for an unloaded atlas or unknown name.
        std::uint32_t Find(std::string_view name) const noexcept;

        /// Encodes an image as the private-use character recognized by InlineFont.
        ///
        /// @param name Exact artwork key.
        /// @return A static three-byte UTF-8 view, empty for an unknown name or unloaded atlas.
        std::string_view Character(std::string_view name) const noexcept;

        /// Creates the guest texture once and releases its CPU staging pixels.
        ///
        /// @note Call on the title thread. A failed allocation prevents further attempts.
        /// @return The cached header, or null when the atlas is unloaded or guest allocation failed.
        GPointer<TextureHeader> Texture();

        /// Replaces the callback for guest texture creation and immediately reports an existing texture.
        ///
        /// @note Register before title startup or on the title thread. Keep callback state alive while
        ///       registered.
        /// @param listener Receives the physical address of the texels outside the atlas lock, or empty to
        ///        unsubscribe.
        void WhenMade(std::function<void(std::uint32_t data)> listener);

        /// Width and height of the largest filtered level in texels.
        static constexpr std::uint32_t FilteredSide = Grid * 128;
        static constexpr std::uint32_t FilteredLevels = 12; ///< Number of levels from FilteredSide down to one texel.
        /// Builds the white atlas with mask alpha from the 128, 64 and 32 pixel artwork, averaging each further
        /// level from its predecessor.
        ///
        /// @return Row-major levels concatenated largest first down to one texel, empty if data is absent or
        ///         damaged.
        std::vector<std::uint32_t> GetFilteredLevels() const;

        /// Reads the bounds of nontransparent pixels in one cell.
        ///
        /// @param index Zero-based index below Count.
        /// @return A normalized rectangle owned by the atlas.
        const SpriteRect& Ink(std::uint32_t index) const noexcept
        {
            return ink[index];
        }

    private:
        /// Decodes the base masks and retains the packed artwork for other resolutions.
        ///
        /// @param assets Root of the runtime's assets.
        /// @return False on an empty, unreadable, oversized or malformed artwork file.
        bool Load(const runner::package::Path& assets);

        std::mutex mutex; ///< Serializes texture creation and listener changes.
        /// Swizzled A8 masks awaiting upload to the title.
        std::vector<std::uint8_t> pixels;
        /// The artwork's file, for its other sizes.
        std::vector<std::uint8_t> data;
        std::function<void(std::uint32_t)> made; ///< Callback receiving the physical texel address after publication.
        GPointer<TextureHeader> texture;         ///< Header at the start of the contiguous guest allocation.
        bool failed = false;                     ///< Records allocation failure to avoid retries on each draw.
        std::array<SpriteRect, Count> ink = {};  ///< Nontransparent cell bounds in normalized atlas coordinates.
    };
}
