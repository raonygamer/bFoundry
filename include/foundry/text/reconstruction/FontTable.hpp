#pragma once

#include <cstdint>
#include <foundry/Export.hpp>
#include <string_view>
#include <vector>

namespace foundry::text
{
    class FOUNDRY_API FontTable
    {
    public:
        std::vector<std::uint8_t> Bytes;
        void Word(int value);
        void Wide(std::uint32_t value);
        void Tag(std::string_view name);
        void Pad();
        void Patch(std::size_t at, std::uint32_t value);
        std::uint32_t GetChecksum() const;
    };
}
