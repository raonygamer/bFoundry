#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>

#include <array>

namespace black
{
    struct Character;
}

namespace foundry::debug
{
    // Moves characters as the game's scripts do (black::Character::place), through the
    // aligned block the game reads the feet and heading from, which it allocates on the
    // game's heap once and keeps as long as the game runs. On the title's thread.
    class FOUNDRY_API CharacterPlacement
    {
    public:
        // Puts character's feet at feet, facing heading, in radians about the vertical:
        // false where the game's heap or its placement is not found.
        bool move(black::Character& character, const std::array<float, 3>& feet, float heading);

    private:
        GPointer<std::array<float, 4>> m_Target;
    };
}
