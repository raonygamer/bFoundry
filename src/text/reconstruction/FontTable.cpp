#include <foundry/text/reconstruction/FontTable.hpp>

namespace foundry::text
{
    void FontTable::Word(int value)
    {
        auto bits = static_cast<std::uint16_t>(value);
        Bytes.push_back(static_cast<std::uint8_t>(bits >> 8));
        Bytes.push_back(static_cast<std::uint8_t>(bits));
    }

    void FontTable::Wide(std::uint32_t value)
    {
        Word(value >> 16);
        Word(value & 0xffff);
    }

    void FontTable::Tag(std::string_view name)
    {
        Bytes.insert(Bytes.end(), name.begin(), name.end());
    }

    void FontTable::Pad()
    {
        Bytes.resize((Bytes.size() + 3) & ~std::size_t(3));
    }

    void FontTable::Patch(std::size_t at, std::uint32_t value)
    {
        for (unsigned i = 0; i < 4; ++i)
            Bytes.at(at + i) = static_cast<std::uint8_t>(value >> (24 - i * 8));
    }

    std::uint32_t FontTable::GetChecksum() const
    {
        std::uint32_t result = {};
        for (std::size_t i = 0; i < Bytes.size(); ++i)
            result += std::uint32_t(Bytes[i]) << (24 - 8 * (i % 4));
        return result;
    }
}
