#pragma once

#include <blackout/GPointer.hpp>
#include <blackout/black/Black.hpp>

#include <cstdint>

namespace blackout
{
    // The game's own heap, through its C runtime's malloc, realloc and free
    // (black::Allocator): for memory the game uses as its own, such as the strings and names
    // its scripts keep. Callable from any thread, as the game's heap takes its own lock.
    // Needs Mod::initialize.
    class GAllocator
    {
    public:
        // Null where the heap has no room, or the game's C runtime is not found.
        static GPointer<void> allocate(std::uint32_t bytes)
        {
            return black::Allocator::malloc ? black::Allocator::malloc(bytes) : nullptr;
        }

        template <typename T>
        static GPointer<T> allocate(std::uint32_t count = 1)
        {
            return allocate(count * static_cast<std::uint32_t>(sizeof(T))).template as<T>();
        }

        template <typename T>
        static GPointer<T> reallocate(GPointer<T> block, std::uint32_t count)
        {
            return black::Allocator::realloc ? black::Allocator::realloc(block.template as<void>(), count * static_cast<std::uint32_t>(sizeof(T))).template as<T>() : nullptr;
        }

        template <typename T>
        static void free(GPointer<T> block)
        {
            if (block && black::Allocator::free)
            {
                black::Allocator::free(block.template as<void>());
            }
        }
    };
}
