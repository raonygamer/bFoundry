#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>

#include <array>

namespace black
{
    struct Character;
}

/// Mission controls exposed by the debug overlay.
namespace foundry::debug
{
    /// Moves characters through the same placement routine as game scripts.
    ///
    /// @note On the title thread, black::Character::Place reads feet and heading with aligned moves. The block is
    ///       allocated once on the game's heap and retained while the game runs.
    class FOUNDRY_API CharacterPlacement
    {
    public:
        /// Changes a character's position and facing.
        ///
        /// @param character Live character in title memory.
        /// @param feet World coordinates of the feet.
        /// @param heading Heading in radians about the vertical.
        /// @return False if the placement routine or its guest storage is unavailable.
        bool Move(black::Character& character, const std::array<float, 3>& feet, float heading);

    private:
        GPointer<std::array<float, 4>> target; ///< Aligned guest block containing three coordinates and one angle.
    };
}
