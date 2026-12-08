#include <foundry/debug/CharacterPlacement.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Character.hpp>

namespace foundry::debug
{
    namespace
    {
        // The placement loads the block with aligned moves.
        constexpr std::uint32_t Alignment = 16;
    }

    bool CharacterPlacement::move(black::Character& character, const std::array<float, 3>& feet, float heading)
    {
        if (!black::Character::place)
        {
            return false;
        }
        if (!m_Target)
        {
            // Room for the block wherever in the first 16 bytes the heap puts it.
            constexpr std::uint32_t Floats = (sizeof(std::array<float, 4>) + Alignment - sizeof(float)) / sizeof(float);
            const GPointer<float> block = GAllocator::allocate<float>(Floats);
            if (!block)
            {
                return false;
            }
            const std::uint32_t misalignment = block.address() % Alignment;
            const std::uint32_t skipped = misalignment != 0 ? (Alignment - misalignment) / sizeof(float) : 0;
            m_Target = (block + skipped).as<std::array<float, 4>>();
        }
        *m_Target = { feet[0], feet[1], feet[2], heading };
        black::Character::place(GPointer<black::Character>::of(&character), m_Target);
        return true;
    }
}
