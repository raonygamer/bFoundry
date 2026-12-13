#include <foundry/debug/CharacterPlacement.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Character.hpp>

namespace foundry::debug
{
    namespace
    {
        /// Alignment in bytes for the position block.
        ///
        /// @note The placement routine reads all four floats with aligned moves.
        constexpr std::uint32_t Alignment = 16;
    }

    bool CharacterPlacement::Move(black::Character& character, const std::array<float, 3>& feet, float heading)
    {
        if (!black::Character::Place)
        {
            return false;
        }
        if (!target)
        {
            // Room for the block wherever in the first 16 bytes the heap puts it.
            constexpr std::uint32_t Floats = (sizeof(std::array<float, 4>) + Alignment - sizeof(float)) / sizeof(float);
            const GPointer<float> block = GAllocator::Allocate<float>(Floats);
            if (!block)
            {
                return false;
            }
            const std::uint32_t misalignment = block.GetAddress() % Alignment;
            const std::uint32_t skipped = misalignment != 0 ? (Alignment - misalignment) / sizeof(float) : 0;
            target = (block + skipped).As<std::array<float, 4>>();
        }
        *target = { feet[0], feet[1], feet[2], heading };
        black::Character::Place(GPointer<black::Character>::Of(&character), target);
        return true;
    }
}
