#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/black/Black.hpp>

#include <cstdint>

namespace foundry
{
    /// Allocates on BLACK's own heap through black::Allocator and its C runtime.
    ///
    /// Use for objects the game owns, including strings and names retained by scripts. The game locks its heap,
    /// so callers may use any thread after Mod::Initialize.
    class GAllocator
    {
    public:
        /// Requests raw storage from the title's malloc.
        ///
        /// @param bytes Number of bytes to allocate.
        /// @return Title block or null if malloc is unavailable or the heap has no room.
        static GPointer<void> Allocate(std::uint32_t bytes)
        {
            return black::Allocator::Malloc ? black::Allocator::Malloc(bytes) : nullptr;
        }

        /// Allocates uninitialized storage for an array on the title heap.
        ///
        /// @tparam T Element type used to compute the byte count.
        /// @param count Number of elements whose total size fits in 32 bits.
        /// @return Title block or null if allocation is unavailable or fails.
        template <typename T>
        static GPointer<T> Allocate(std::uint32_t count = 1)
        {
            return Allocate(count * static_cast<std::uint32_t>(sizeof(T))).template As<T>();
        }

        /// Resizes a title allocation through realloc.
        ///
        /// A successful move invalidates the old address. For a nonzero size retain the old pointer until the
        /// call succeeds.
        ///
        /// @tparam T Element type used to compute the new size.
        /// @param block Block allocated on the title heap, or null.
        /// @param count New element count whose byte size fits in 32 bits.
        /// @return Resized block or null if realloc is unavailable or fails.
        template <typename T>
        static GPointer<T> Reallocate(GPointer<T> block, std::uint32_t count)
        {
            return black::Allocator::Realloc ? black::Allocator::Realloc(block.template As<void>(), count * static_cast<std::uint32_t>(sizeof(T))).template As<T>() : nullptr;
        }

        /// Releases title storage without running destructors, doing nothing for null or unavailable free.
        ///
        /// @tparam T Type associated with the block.
        /// @param block Start of a live title allocation, or null.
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
