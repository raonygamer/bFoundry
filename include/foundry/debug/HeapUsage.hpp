#pragma once

#include <bjit/guest/Memory.hpp>
#include <foundry/Export.hpp>

#include <cstdint>
#include <optional>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::debug
{
    /// Live footprint of the game's process heap. Occupied bytes include allocator metadata.
    struct HeapUsage
    {
        bjit::guest::Address Address = 0; ///< Guest heap base.
        std::uint32_t Segments = 0;       ///< Segment headers found in the heap.
        std::uint32_t LargeBlocks = 0;    ///< Allocations outside the segment tables.
        std::uint64_t Reserved = 0;       ///< Total reserved bytes including large blocks.
        std::uint64_t Committed = 0;      ///< Bytes backed by guest pages.
        std::uint64_t Free = 0;           ///< Committed segment space available on free lists.

        /// Samples the title's allocation metadata without entering the guest or taking its heap lock.
        ///
        /// @param machine Machine hosting the title.
        /// @return No reading for missing mappings, inconsistent counters or an interrupted list update.
        FOUNDRY_API static std::optional<HeapUsage> Read(const bjit::guest::Machine& machine);
    };
}
