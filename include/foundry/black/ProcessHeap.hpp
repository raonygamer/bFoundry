#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace black
{
    struct ProcessHeap;

    /// Prefix of an Xbox heap segment. The first segment also contains its owning heap.
    struct HeapSegment
    {
        foundry::Padding<0x10> Unknown0;         ///< Unmapped segment entry.
        std::uint32_t Signature;                 ///< Segment signature 0xFFEEFFEE.
        foundry::Padding<4> Unknown14;           ///< Segment flags.
        foundry::GPointer<ProcessHeap> Owner;    ///< Owning heap.
        foundry::Padding<0x24 - 0x1C> Unknown1C; ///< Fields before the page count.
        std::uint32_t Pages;                     ///< Reservation in guest pages.
        foundry::Padding<0x30 - 0x28> Unknown28; ///< Bounds of the entry area.
        std::uint32_t Uncommitted;               ///< Reserved pages without backing.
    };

    struct VirtualBlock;

    /// Sentinel or list node in the heap's separate virtual allocation list.
    struct HeapLinks
    {
        foundry::GPointer<VirtualBlock> Next;     ///< Following node, or the heap sentinel.
        foundry::GPointer<VirtualBlock> Previous; ///< Preceding node, or the heap sentinel.
    };

    /// Allocation outside the segment free lists, linked by the allocator at 0x28C61.
    struct VirtualBlock
    {
        HeapLinks Links;                     ///< Intrusive node at the allocation base.
        foundry::Padding<0x18 - 8> Unknown8; ///< Fields before allocation sizes.
        std::uint32_t Committed;             ///< Bytes backed by guest pages.
        std::uint32_t Reserved;              ///< Bytes reserved, including metadata.
    };

    /// The title's C runtime heap used by Allocator. Size classes and free counts use 16-byte units.
    struct ProcessHeap
    {
        /// Process heap pointer read by the getter at 0x26FE9.
        FOUNDRY_API static foundry::GPointer<foundry::GPointer<ProcessHeap>>::Resolved Current;

        foundry::Padding<0x10> Unknown0;                         ///< Initial heap entry.
        std::uint32_t Signature;                                 ///< Heap signature 0xEEFFEEFF.
        foundry::Padding<0x30 - 0x14> Unknown14;                 ///< Flags and allocation policy.
        std::uint32_t FreeUnits;                                 ///< Total free segment space in allocation units.
        foundry::Padding<0x58 - 0x34> Unknown34;                 ///< Fields before the virtual list.
        HeapLinks Large;                                         ///< Circular list of blocks outside the segments.
        std::array<foundry::GPointer<HeapSegment>, 64> Segments; ///< Occupied slots point to segment headers.

        /// @param heap Mapped address of this heap in the title.
        /// @return The list head's guest address, also used to end iteration.
        static foundry::GPointer<VirtualBlock> GetSentinel(foundry::GPointer<ProcessHeap> heap)
        {
            return foundry::GPointer<VirtualBlock>(heap.GetAddress() + offsetof(ProcessHeap, Large));
        }
    };

    static_assert(offsetof(ProcessHeap, FreeUnits) == 0x30);
    static_assert(offsetof(ProcessHeap, Large) == 0x58);
    static_assert(offsetof(ProcessHeap, Segments) == 0x60);
    static_assert(offsetof(HeapSegment, Pages) == 0x24);
    static_assert(offsetof(HeapSegment, Uncommitted) == 0x30);
    static_assert(offsetof(VirtualBlock, Committed) == 0x18);
}
