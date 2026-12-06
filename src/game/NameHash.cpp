#include <foundry/game/NameHash.hpp>

#include <foundry/black/Black.hpp>

namespace foundry::game
{
    std::uint32_t nameHash(std::string_view name) noexcept
    {
        const std::uint32_t* const table = black::StringTable::hashTable.get();
        std::uint32_t result = ~0u;
        for (const char character : name)
        {
            const auto index = (result & 0xFFu) ^ static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(character)));
            result = static_cast<std::uint32_t>(static_cast<std::int32_t>(result) >> 8) ^ table[index & 0xFFu];
        }
        return result;
    }
}
