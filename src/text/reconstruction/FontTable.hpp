#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace blackout::text
{
    class FontTable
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
