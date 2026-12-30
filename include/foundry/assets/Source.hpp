#pragma once

#include <foundry/Export.hpp>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <vector>

/// Disc assets imported into another level without entering the source mission.
namespace foundry::assets
{
    /// Disc coordinates. Level numbers follow the disc, including the gap at level two.
    struct FOUNDRY_API Source
    {
        std::uint8_t Level;     ///< Level folder.
        std::uint8_t Stage = 1; ///< Stage folder.
        std::uint16_t Unit = 0; ///< One-based unit or zero for the level's shared cast.

        /// @return The original stage or unit file, empty when it is unavailable.
        std::vector<std::byte> ReadStage() const;
        /// @return The original spatial unit file, empty for a shared cast or missing unit.
        std::vector<std::byte> ReadGeometry() const;
        /// @return The stage weapon package, empty if unavailable.
        std::vector<std::byte> ReadWeapons() const;

        /// @param other Other file coordinates.
        /// @return Lexicographic order for per-source caches.
        auto operator<=>(const Source& other) const = default;
    };
}
