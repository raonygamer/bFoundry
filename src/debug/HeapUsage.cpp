#include <bjit/guest/Machine.hpp>
#include <foundry/black/ProcessHeap.hpp>
#include <foundry/debug/HeapUsage.hpp>

#include <span>
#include <type_traits>

namespace foundry::debug
{
    namespace
    {
        /// @tparam T Title layout copied under bJIT's mapping lock.
        /// @param machine Owner of the guest mapping.
        /// @param source Guest record.
        /// @param value Destination, unchanged for inaccessible ranges.
        /// @return Whether the complete record was mapped.
        template <typename T>
        bool Copy(const bjit::guest::Machine& machine, GPointer<T> source, T& value)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            return source && machine.ReadMemory(source.GetAddress(), std::as_writable_bytes(std::span(&value, 1)));
        }
    }

    std::optional<HeapUsage> HeapUsage::Read(const bjit::guest::Machine& machine)
    {
        GPointer<black::ProcessHeap> base;
        black::ProcessHeap heap;
        if (!Copy(machine, black::ProcessHeap::Current.GetPointer(), base) || !Copy(machine, base, heap) || heap.Signature != 0xEEFFEEFF)
        {
            return std::nullopt;
        }
        constexpr std::uint64_t Page = bjit::guest::PageSize;
        constexpr std::uint64_t Unit = 16;
        HeapUsage result;
        result.Address = base.GetAddress();
        result.Free = heap.FreeUnits * Unit;
        for (const auto pointer : heap.Segments)
        {
            if (!pointer)
            {
                continue;
            }
            black::HeapSegment segment;
            if (!Copy(machine, pointer, segment) || segment.Signature != 0xFFEEFFEE || segment.Owner != base || segment.Uncommitted > segment.Pages)
            {
                return std::nullopt;
            }
            result.Segments++;
            result.Reserved += segment.Pages * Page;
            result.Committed += (segment.Pages - segment.Uncommitted) * Page;
        }
        if (!result.Segments || result.Free > result.Committed)
        {
            return std::nullopt;
        }
        const auto sentinel = black::ProcessHeap::GetSentinel(base);
        auto previous = sentinel;
        auto current = heap.Large.Next;
        while (current != sentinel)
        {
            // A torn list or a bad pointer must never keep the sampler walking a cycle.
            constexpr std::size_t MaxVisits = 4096;
            black::VirtualBlock block;
            if (result.LargeBlocks >= MaxVisits || !Copy(machine, current, block) || block.Links.Previous != previous ||
                !block.Committed || block.Committed > block.Reserved)
            {
                return std::nullopt;
            }
            result.LargeBlocks++;
            result.Reserved += block.Reserved;
            result.Committed += block.Committed;
            previous = current;
            current = block.Links.Next;
        }
        black::ProcessHeap check;
        if (previous != heap.Large.Previous || result.Reserved > (1ull << 32) || !Copy(machine, base, check) ||
            check.Signature != heap.Signature || check.Segments != heap.Segments || check.Large.Next != heap.Large.Next ||
            check.Large.Previous != heap.Large.Previous || check.FreeUnits != heap.FreeUnits)
        {
            return std::nullopt;
        }
        return result;
    }
}
