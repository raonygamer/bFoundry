#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/black/Black.hpp>

#include <cstdint>

namespace foundry
{
    // The game's own heap, through its C runtime's malloc, realloc and free
    // (black::Allocator): for memory the game uses as its own, such as the strings and names
    // its scripts keep. Callable from any thread, as the game's heap takes its own lock.
    // Needs Mod::initialize.
    class GAllocator
    {
    public:
        // Null where the heap has no room, or the game's C runtime is not found.
        static GPointer<void> Allocate(std::uint32_t bytes)
        {
            return black::Allocator::Malloc ? black::Allocator::Malloc(bytes) : nullptr;
        }

        template <typename T>
        static GPointer<T> Allocate(std::uint32_t count = 1)
        {
            return Allocate(count * static_cast<std::uint32_t>(sizeof(T))).template As<T>();
        }

        template <typename T>
        static GPointer<T> Reallocate(GPointer<T> block, std::uint32_t count)
        {
            return black::Allocator::Realloc ? black::Allocator::Realloc(block.template As<void>(), count * static_cast<std::uint32_t>(sizeof(T))).template As<T>() : nullptr;
        }

        template <typename T>
        static void Free(GPointer<T> block)
        {
            if (block && black::Allocator::Free)
            {
                black::Allocator::Free(block.template As<void>());
            }
        }
    };
}
