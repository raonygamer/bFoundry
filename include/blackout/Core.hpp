#pragma once
#include <blackout/ModAPI.hpp>
#include <type_traits>

namespace blackout
{
    struct Core
    {
        bool (*Read)(std::uint32_t address, void* output, std::size_t size);
        bool (*ReadSymbol)(const char* symbol, std::uint32_t offset, void* output, std::size_t size);

        template <class T>
        bool readValue(std::uint32_t address, T& value) const
        {
            static_assert(std::is_trivially_copyable_v<T>);
            return read(address, &value, sizeof(value));
        }

        bool read(std::uint32_t address, void* output, std::size_t size) const
        {
            return Read(address, output, size);
        }

        bool readSymbol(const char* symbol, std::uint32_t offset, void* output, std::size_t size) const
        {
            return ReadSymbol(symbol, offset, output, size);
        }
    };

    inline constexpr char CoreService[] = "blackout-core.memory.1";
}
