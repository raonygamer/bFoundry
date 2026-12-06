#pragma once

#include <foundry/Export.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::game
{
    // The game's hash of a name (0xBF2A0), by which it finds string IDs, natives and extern
    // variables: a CRC over black::StringTable::hashTable, from all bits set, each character
    // sign-extended and the shift arithmetic, as the game's. Names are ASCII; a character
    // past 0x7F gives what the game would not, as its index leaves the table there.
    FOUNDRY_API std::uint32_t nameHash(std::string_view name) noexcept;
}
