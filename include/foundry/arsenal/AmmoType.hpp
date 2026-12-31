#pragma once

#include <cstdint>
#include <string>

/// Weapons and ammunition added beside the ones BLACK shipped with.
namespace foundry::arsenal
{
    /// One kind of ammunition as its owner describes it.
    struct AmmoType
    {
        /// Qualified name, as "my_mod:heavy_slug". Registering it again updates the type and keeps its number.
        std::string Name;
        std::uint16_t Limit = 0; ///< Most rounds a character carries outside the weapon, at least one.
        std::uint16_t Box = 0;   ///< Rounds in a box found on the ground, zero for a kind without boxes.
    };
}
