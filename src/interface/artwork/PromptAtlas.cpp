#include "PromptAtlas.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <span>
#include <vector>

namespace presentation
{
    namespace
    {
        using Atlas = PromptAtlas;

        bool unpack(std::span<const std::uint8_t> source, std::span<std::uint8_t> mask)
        {
            while (!mask.empty() && !source.empty())
            {
                const auto tag = source.front();
                const std::size_t count = 1 + (tag & 127), bytes = tag & 128 ? 1 : count;
                source = source.subspan(1);
                if (count > mask.size() || bytes > source.size())
                    return false;
                if (tag & 128)
                    std::fill_n(mask.begin(), count, source.front());
                else
                    std::copy_n(source.begin(), count, mask.begin());
                source = source.subspan(bytes);
                mask = mask.subspan(count);
            }
            return mask.empty();
        }

        constexpr auto mortonOffsets()
        {
            std::array<unsigned, Atlas::Side> offsets{};
            for (unsigned i = 0; i < offsets.size(); ++i)
                for (unsigned bit = 0; (1u << bit) < offsets.size(); ++bit)
                    offsets[i] |= ((i >> bit) & 1u) << (2 * bit);
            return offsets;
        }
    }

    PromptAtlas& PromptAtlas::instance()
    {
        static PromptAtlas s_Atlas;
        return s_Atlas;
    }

    const blackout::SpriteAtlas& PromptAtlas::names()
    {
        static constexpr blackout::SpriteAtlas s_Names{ [](const char* name) -> std::uint32_t
        {
            if (!name || !instance().texture())
                return 0;
            const auto it = std::ranges::lower_bound(ArtworkEntries, std::string_view(name), {}, &ArtworkEntry::Name);
            return it != std::end(ArtworkEntries) && it->Name == name ? static_cast<std::uint32_t>(it - ArtworkEntries + 1) : 0;
        } };
        return s_Names;
    }

    const blackout::SpriteFont& PromptAtlas::font()
    {
        static constexpr auto s_Codes = []
        {
            std::array<std::array<char, 4>, Count> codes{};
            for (unsigned i = 0; i < Count; ++i)
            {
                const unsigned c = First + i;
                codes[i] = { char(0xe0 | (c >> 12)), char(0x80 | ((c >> 6) & 63)), char(0x80 | (c & 63)), 0 };
            }
            return codes;
        }();
        static constexpr blackout::SpriteFont s_Font{ [](const char* name) -> const char*
        {
            const auto image = names().find(name);
            return image ? s_Codes[image - 1].data() : nullptr;
        } };
        return s_Font;
    }

    bool PromptAtlas::start(const blackout::ModAPI& api)
    {
        if (!m_Memory.emplace(api, blackout::GuestGraphicsMemoryService))
            return false;
        const auto path = std::filesystem::u8path(api.Directory) / "assets/prompts/icons.bin";
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file || file.tellg() <= 0 || file.tellg() > 16 * 1024 * 1024)
            return false;
        std::vector<std::uint8_t> data(static_cast<std::size_t>(file.tellg()));
        if (!file.seekg(0).read(reinterpret_cast<char*>(data.data()), data.size()))
            return false;
        constexpr unsigned payload = 128;
        const auto address = (*m_Memory)->allocate(payload + Side * Side * sizeof(std::uint32_t), 128);
        if (!address)
            return false;
        std::fill_n(blackout::GPointer<std::uint8_t>(address).resolve(), payload, std::uint8_t{});
        auto pixels = blackout::GPointer<std::uint32_t>(address + payload);
        std::fill_n(pixels.resolve(), Side * Side, 0x00ffffffu);
        static constexpr auto s_Morton = mortonOffsets();
        for (unsigned i = 0; i < Count; ++i)
        {
            std::array<std::uint8_t, Cell * Cell> mask;
            const auto offset = ArtworkEntries[i].Offsets[1];
            if (offset >= data.size() || !unpack(std::span(data).subspan(offset), mask))
            {
                (*m_Memory)->free(address);
                return false;
            }
            unsigned l = Cell, t = Cell, r = 0, b = 0;
            const unsigned col = i % Grid * Cell, row = i / Grid * Cell;
            for (unsigned y = 0; y < Cell; ++y)
                for (unsigned x = 0; x < Cell; ++x)
                {
                    const auto alpha = mask[y * Cell + x];
                    if (!alpha)
                        continue;
                    l = std::min(l, x);
                    r = std::max(r, x + 1);
                    t = std::min(t, y);
                    b = std::max(b, y + 1);
                    pixels[s_Morton[col + x] | (s_Morton[row + y] << 1)] = (std::uint32_t(alpha) << 24) | 0xffffff;
                }
            m_Ink[i] = { float(col + l) / Side, float(row + t) / Side, float(col + r) / Side, float(row + b) / Side };
        }
        m_Texture = blackout::GPointer<retail::Texture>(address);
        *m_Texture = { 0x40001, (*m_Memory)->physicalAddress(pixels.address()), 0, 0x0aa10620, 0 };
        return true;
    }

    void PromptAtlas::stop()
    {
        if (m_Texture)
            (*m_Memory)->retireResource(m_Texture.address());
        m_Texture = {};
        m_Memory.reset();
    }

    blackout::GPointer<retail::Texture> PromptAtlas::texture() const
    {
        return m_Texture;
    }

    const SpriteRect& PromptAtlas::ink(unsigned index) const
    {
        return m_Ink[index];
    }
}
