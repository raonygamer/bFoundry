#include <blackout/interface/artwork/PromptAtlas.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/Logger.hpp>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <span>

namespace blackout::interface
{
    namespace
    {
        // The masks are 32, 64 and 128 pixels square; the atlas takes the 64.
        constexpr std::size_t CellMask = 1;
        constexpr std::uintmax_t MostBytes = 16 * 1024 * 1024;

        // The kernel's MmAllocateContiguousMemory, ordinal 165, stdcall, as the title calls
        // it through its thunk table: memory the GPU reads, in the physical window.
        constexpr bjit::Address AllocateContiguous = 0x80000000 | 165;
        constexpr bjit::Address PhysicalWindow = 0x80000000;

        // A swizzled 1024 by 1024 A8R8G8B8 2D texture of one level, in DMA context A.
        constexpr std::uint32_t TextureFormat = 0x0AA10621;
        // A texture, with one reference, the atlas's, which the GPU never drops.
        constexpr std::uint32_t TextureCommon = 0x00040001;
        // Room for the header before the pixels, which the GPU reads aligned.
        constexpr std::uint32_t HeaderRoom = 128;

        // A mask from its run-length coding: a byte with its top bit set repeats the next
        // 1 plus its low bits times; one without copies that many bytes after it.
        bool unpack(std::span<const std::uint8_t> source, std::span<std::uint8_t> mask)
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

        // Each coordinate's bits, spread to every other bit, for a swizzled texture's order.
        constexpr std::array<std::uint32_t, PromptAtlas::Side> spread()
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

        constexpr std::array<std::array<char, 4>, PromptAtlas::Count> characters()
        {
            std::array<std::array<char, 4>, PromptAtlas::Count> codes = {};
            for (std::uint32_t index = 0; index < PromptAtlas::Count; ++index)
            {
                const std::uint32_t code = PromptAtlas::First + index;
                codes[index] = { static_cast<char>(0xE0 | (code >> 12)), static_cast<char>(0x80 | ((code >> 6) & 63)), static_cast<char>(0x80 | (code & 63)), 0 };
            }
            return codes;
        }

        constexpr auto Spread = spread();
        constexpr auto Characters = characters();
    }

    bool PromptAtlas::load(const std::filesystem::path& assets)
    {
        const std::filesystem::path path = assets / "prompts" / "icons.bin";
        std::error_code error;
        const std::uintmax_t size = std::filesystem::file_size(path, error);
        if (error || size == 0 || size > MostBytes)
        {
            Logger::warn("the prompts' artwork is missing from {}", path.string());
            return false;
        }
        std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
        std::ifstream file(path, std::ios::binary);
        if (!file.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size())))
        {
            Logger::warn("the prompts' artwork could not be read from {}", path.string());
            return false;
        }
        std::vector<std::uint32_t> pixels(std::size_t{ Side } * Side, 0x00FFFFFFu);
        std::array<std::uint8_t, Cell * Cell> mask = {};
        for (std::uint32_t index = 0; index < Count; ++index)
        {
            const std::uint32_t offset = ArtworkEntries[index].Offsets[CellMask];
            if (offset >= data.size() || !unpack(std::span(data).subspan(offset), mask))
            {
                Logger::warn("the prompts' artwork in {} is damaged at {}", path.string(), ArtworkEntries[index].Name);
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
                    pixels[Spread[column + x] | (Spread[row + y] << 1)] = (std::uint32_t{ alpha } << 24) | 0xFFFFFFu;
                }
            }
            constexpr float side = Side;
            m_Ink[index] = { static_cast<float>(column + left) / side, static_cast<float>(row + top) / side, static_cast<float>(column + right) / side, static_cast<float>(row + bottom) / side };
        }
        std::scoped_lock lock(m_Mutex);
        m_Pixels = std::move(pixels);
        return true;
    }

    std::uint32_t PromptAtlas::find(std::string_view name) const noexcept
    {
        if (!loaded())
        {
            return 0;
        }
        const auto entry = std::ranges::lower_bound(ArtworkEntries, name, {}, &ArtworkEntry::Name);
        return entry != ArtworkEntries.end() && entry->Name == name ? static_cast<std::uint32_t>(entry - ArtworkEntries.begin() + 1) : 0;
    }

    std::string_view PromptAtlas::character(std::string_view name) const noexcept
    {
        const std::uint32_t image = find(name);
        return image != 0 ? std::string_view(Characters[image - 1].data(), 3) : std::string_view();
    }

    GPointer<TextureHeader> PromptAtlas::texture()
    {
        std::scoped_lock lock(m_Mutex);
        if (m_Texture || m_Failed || m_Pixels.empty())
        {
            return m_Texture;
        }
        const std::uint32_t bytes = static_cast<std::uint32_t>(m_Pixels.size() * sizeof(std::uint32_t));
        const GPointer<std::uint8_t> block = GFunction<GPointer<std::uint8_t>(std::uint32_t)>(AllocateContiguous)(HeaderRoom + bytes);
        if (!block)
        {
            Logger::warn("the console's memory has no room for the prompts' artwork");
            m_Failed = true;
            return nullptr;
        }
        std::memset(block.get(), 0, HeaderRoom);
        std::memcpy(block.get() + HeaderRoom, m_Pixels.data(), bytes);
        const GPointer<TextureHeader> header = block.as<TextureHeader>();
        *header = { TextureCommon, block.address() + HeaderRoom - PhysicalWindow, 0, TextureFormat, 0 };
        m_Pixels = {};
        m_Texture = header;
        return m_Texture;
    }
}
