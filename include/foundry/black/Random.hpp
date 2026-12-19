#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>

#include <cstdint>

namespace black
{
    /// A source of random numbers. Each part of the game that draws them keeps its own.
    ///
    /// @note Every draw is inline: it turns Sum by 16 bits, its high half sign-extended, and adds Carry, then adds the
    ///       result to Carry (0x1CF13B).
    struct Random
    {
        std::uint32_t Sum;   ///< The number drawn last.
        std::uint32_t Carry; ///< Running total of the numbers drawn.

        /// Starts the sequence over, as the game does with 0x2B9D6F8 for most of them (0x1C2625).
        ///
        /// @param seed Start of the sequence.
        void Seed(std::uint32_t seed) noexcept
        {
            Sum = ~seed;
            Carry = seed;
        }

        /// The particles', which a level's load seeds with the frame counter (0x168741). The emitters draw from it,
        /// from 0x159CDE to 0x16BFB0.
        FOUNDRY_API static foundry::GPointer<Random>::Resolved Particles;
        /// The weapons': a shot's spread draws from it (0x1CF13B).
        FOUNDRY_API static foundry::GPointer<Random>::Resolved Weapons;
    };

    static_assert(sizeof(Random) == 8);
}
