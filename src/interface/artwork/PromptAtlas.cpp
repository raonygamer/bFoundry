#include <foundry/interface/artwork/PromptAtlas.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/Logger.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <span>

namespace foundry::interface
{
    /// Packed prompt decoding and console texture layout.
    namespace
    {
        /// The masks are 32, 64 and 128 pixels square; the atlas takes the 64.
        constexpr std::size_t CellMask = 1;
        /// Authored mask dimensions in ArtworkEntry::Offsets order.
        constexpr std::array<std::uint32_t, 3> MaskSides = { 32, 64, 128 };
        /// Upper bound on packed bytes read before validating mask offsets.
        constexpr std::uintmax_t MostBytes = 16 * 1024 * 1024;

        /// Where the physical window of Kernel::MmAllocateContiguousMemory's memory starts.
        constexpr bjit::guest::Address PhysicalWindow = 0x80000000;

        /// A swizzled 1024 by 1024 A8R8G8B8 2D texture of one level, in DMA context A.
        constexpr std::uint32_t TextureFormat = 0x0AA10621;
        /// A texture, with one reference, the atlas's, which the GPU never drops.
        constexpr std::uint32_t TextureCommon = 0x00040001;
        /// Room for the header before the pixels, which the GPU reads aligned.
        constexpr std::uint32_t HeaderRoom = 128;

        /// Expands one run-length coded alpha mask.
        ///
        /// A mask from its run-length coding: a byte with its top bit set repeats the next 1 plus its low bits
        /// times; one without copies that many bytes after it.
        ///
        /// @param source Bytes starting at the first run, possibly followed by other masks.
        /// @param mask Output pixels for the expected dimensions.
        /// @return True if the mask is filled. A truncated or oversized run leaves partial output and returns
        ///         false.
        bool Unpack(std::span<const std::uint8_t> source, std::span<std::uint8_t> mask)
        {
            while (!mask.empty() && !source.empty())
            {
                const std::uint8_t tag = source.front();
                const std::size_t count = 1 + (tag & 127);
                const std::size_t bytes = (tag & 128) != 0 ? 1 : count;
                source = source.subspan(1);
                if (count > mask.size() || bytes > source.size())
                {
                    return false;
                }
                if ((tag & 128) != 0)
                {
                    std::fill_n(mask.begin(), count, source.front());
                }
                else
                {
                    std::copy_n(source.begin(), count, mask.begin());
                }
                source = source.subspan(bytes);
                mask = mask.subspan(count);
            }
            return mask.empty();
        }

        /// Precomputes one axis of a swizzled texel address.
        ///
        /// @return Coordinate bits in even positions for interleaving with the other axis.
        constexpr std::array<std::uint32_t, PromptAtlas::Side> GetSpread()
        {
            std::array<std::uint32_t, PromptAtlas::Side> offsets = {};
            for (std::uint32_t index = 0; index < offsets.size(); ++index)
            {
                for (std::uint32_t bit = 0; (1u << bit) < offsets.size(); ++bit)
                {
                    offsets[index] |= ((index >> bit) & 1u) << (2 * bit);
                }
            }
            return offsets;
        }

        /// Encodes private-use characters in atlas order.
        ///
        /// @return One terminated three-byte UTF-8 encoding per image.
        constexpr std::array<std::array<char, 4>, PromptAtlas::Count> GetCharacters()
        {
            std::array<std::array<char, 4>, PromptAtlas::Count> codes = {};
            for (std::uint32_t index = 0; index < PromptAtlas::Count; ++index)
            {
                const std::uint32_t code = PromptAtlas::First + index;
                codes[index] = { static_cast<char>(0xE0 | (code >> 12)), static_cast<char>(0x80 | ((code >> 6) & 63)), static_cast<char>(0x80 | (code & 63)), 0 };
            }
            return codes;
        }

        constexpr auto Spread = GetSpread();         ///< Coordinate offsets used to interleave columns and rows.
        constexpr auto Characters = GetCharacters(); ///< Static UTF-8 storage borrowed by PromptAtlas::Character.
    }

    bool PromptAtlas::Load(const std::filesystem::path& assets)
    {
        const std::filesystem::path path = assets / "prompts" / "icons.bin";
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(path, error);
        if (error || size == 0 || size > MostBytes)
        {
            Logger::Warn("interface: prompt artwork missing: {}", path.string());
            return false;
        }
        std::vector<std::uint8_t> contents(static_cast<std::size_t>(size));
        std::ifstream file(path, std::ios::binary);
        if (!file.read(reinterpret_cast<char*>(contents.data()), static_cast<std::streamsize>(contents.size())))
        {
            Logger::Warn("interface: prompt artwork unreadable: {}", path.string());
            return false;
        }
        std::vector<std::uint32_t> texels(std::size_t{ Side } * Side, 0x00FFFFFFu);
        std::array<std::uint8_t, Cell * Cell> mask = {};
        for (std::uint32_t index = 0; index < Count; ++index)
        {
            const std::uint32_t offset = ArtworkEntries[index].Offsets[CellMask];
            if (offset >= contents.size() || !Unpack(std::span(contents).subspan(offset), mask))
            {
                Logger::Warn("interface: prompt artwork {} damaged at {}", path.string(), ArtworkEntries[index].Name);
                return false;
            }
            std::uint32_t left = Cell;
            std::uint32_t top = Cell;
            std::uint32_t right = 0;
            std::uint32_t bottom = 0;
            const std::uint32_t column = index % Grid * Cell;
            const std::uint32_t row = index / Grid * Cell;
            for (std::uint32_t y = 0; y < Cell; ++y)
            {
                for (std::uint32_t x = 0; x < Cell; ++x)
                {
                    const std::uint8_t alpha = mask[y * Cell + x];
                    if (alpha == 0)
                    {
                        continue;
                    }
                    left = std::min(left, x);
                    right = std::max(right, x + 1);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y + 1);
                    texels[Spread[column + x] | (Spread[row + y] << 1)] = (std::uint32_t{ alpha } << 24) | 0xFFFFFFu;
                }
            }
            constexpr float Extent = Side;
            ink[index] = { static_cast<float>(column + left) / Extent, static_cast<float>(row + top) / Extent, static_cast<float>(column + right) / Extent, static_cast<float>(row + bottom) / Extent };
        }
        std::scoped_lock lock(mutex);
        pixels = std::move(texels);
        data = std::move(contents);
        return true;
    }

    std::vector<std::uint32_t> PromptAtlas::GetFilteredLevels() const
    {
        if (data.empty())
        {
            return {};
        }
        std::size_t total = 0;
        for (std::uint32_t level = 0; level < FilteredLevels; ++level)
        {
            const std::size_t side = std::max(FilteredSide >> level, 1u);
            total += side * side;
        }
        static_assert(FilteredSide >> (FilteredLevels - 1) == 1);
        std::vector<std::uint32_t> texels(total, 0x00FFFFFFu);
        std::vector<std::uint8_t> mask;
        std::size_t start = 0;
        for (std::uint32_t level = 0; level < FilteredLevels; ++level)
        {
            const std::uint32_t side = FilteredSide >> level;
            const std::span<std::uint32_t> image(texels.data() + start, std::size_t{ side } * side);
            const std::uint32_t cell = side / Grid;
            // The artwork's own sizes, largest first; the others from the level above.
            const auto own = std::ranges::find(MaskSides, cell);
            if (own != MaskSides.end())
            {
                const std::size_t which = static_cast<std::size_t>(own - MaskSides.begin());
                mask.resize(std::size_t{ cell } * cell);
                for (std::uint32_t index = 0; index < Count; ++index)
                {
                    const std::uint32_t offset = ArtworkEntries[index].Offsets[which];
                    if (offset >= data.size() || !Unpack(std::span(data).subspan(offset), mask))
                    {
                        return {};
                    }
                    const std::uint32_t column = index % Grid * cell;
                    const std::uint32_t row = index / Grid * cell;
                    for (std::uint32_t y = 0; y < cell; ++y)
                    {
                        for (std::uint32_t x = 0; x < cell; ++x)
                        {
                            image[std::size_t{ row + y } * side + column + x] = (std::uint32_t{ mask[y * cell + x] } << 24) | 0xFFFFFFu;
                        }
                    }
                }
            }
            else
            {
                const std::uint32_t above = side * 2;
                const std::span<const std::uint32_t> source(texels.data() + start - std::size_t{ above } * above, std::size_t{ above } * above);
                for (std::uint32_t y = 0; y < side; ++y)
                {
                    for (std::uint32_t x = 0; x < side; ++x)
                    {
                        const std::size_t corner = std::size_t{ y } * 2 * above + std::size_t{ x } * 2;
                        const std::uint32_t sum = (source[corner] >> 24) + (source[corner + 1] >> 24) + (source[corner + above] >> 24) + (source[corner + above + 1] >> 24);
                        image[std::size_t{ y } * side + x] = ((sum + 2) / 4 << 24) | 0xFFFFFFu;
                    }
                }
            }
            start += image.size();
        }
        return texels;
    }

    void PromptAtlas::WhenMade(std::function<void(std::uint32_t)> listener)
    {
        std::uint32_t physicalAddress = 0;
        {
            std::scoped_lock lock(mutex);
            made = std::move(listener);
            if (texture)
            {
                physicalAddress = texture->Data;
            }
        }
        if (physicalAddress != 0 && made)
        {
            made(physicalAddress);
        }
    }

    std::uint32_t PromptAtlas::Find(std::string_view name) const noexcept
    {
        if (!IsLoaded())
        {
            return 0;
        }
        const auto entry = std::ranges::lower_bound(ArtworkEntries, name, {}, &ArtworkEntry::Name);
        return entry != ArtworkEntries.end() && entry->Name == name ? static_cast<std::uint32_t>(entry - ArtworkEntries.begin() + 1) : 0;
    }

    std::string_view PromptAtlas::Character(std::string_view name) const noexcept
    {
        const std::uint32_t image = Find(name);
        return image != 0 ? std::string_view(Characters[image - 1].data(), 3) : std::string_view();
    }

    GPointer<TextureHeader> PromptAtlas::Texture()
    {
        std::unique_lock lock(mutex);
        if (texture || failed || pixels.empty())
        {
            return texture;
        }
        const std::uint32_t bytes = static_cast<std::uint32_t>(pixels.size() * sizeof(std::uint32_t));
        const GPointer<std::uint8_t> block = black::Kernel::MmAllocateContiguousMemory(HeaderRoom + bytes);
        if (!block)
        {
            Logger::Warn("interface: prompt artwork allocation failed in title memory");
            failed = true;
            return nullptr;
        }
        std::memset(block.Get(), 0, HeaderRoom);
        std::memcpy(block.Get() + HeaderRoom, pixels.data(), bytes);
        const GPointer<TextureHeader> header = block.As<TextureHeader>();
        *header = { TextureCommon, block.GetAddress() + HeaderRoom - PhysicalWindow, 0, TextureFormat, 0 };
        pixels = {};
        texture = header;
        const std::function<void(std::uint32_t)> listener = made;
        lock.unlock();
        if (listener)
        {
            listener(header->Data);
        }
        return header;
    }
}
