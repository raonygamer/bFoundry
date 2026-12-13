#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::game
{
    /// Computes the game identifier used for strings, native calls and external variables.
    ///
    /// @param name ASCII spelling, hashed as supplied.
    /// @return The 32-bit hash, all bits set for an empty name.
    /// @note Requires the resolved black::StringTable::HashTable. The routine at 0xBF2A0 uses a CRC seeded with
    ///       all bits set, sign-extended characters and arithmetic shifts. For bytes above 0x7F its index leaves
    ///       the table, while this implementation masks it to eight bits.
    FOUNDRY_API std::uint32_t NameHash(std::string_view name) noexcept;
}
