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
        void word(int value);
        void wide(std::uint32_t value);
        void tag(std::string_view name);
        void pad();
        void patch(std::size_t at, std::uint32_t value);
        std::uint32_t checksum() const;
    };
}
