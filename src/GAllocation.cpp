#include <foundry/GAllocation.hpp>

#include <bjit/guest/Machine.hpp>

#include <atomic>
#include <utility>

namespace foundry
{
    /// Guest address ranges available to the runtime.
    namespace
    {
        /// A search range, shared by all owners. Only bJIT decides which pages are free.
        struct Window
        {
            bjit::guest::Address Begin;                     ///< First address to try.
            bjit::guest::Address End;                       ///< Exclusive upper bound.
            std::atomic<bjit::guest::Address> Next = Begin; ///< Hint to skip occupied pages on the next search.

            /// Skips the last successful reservation, then tries the full range on exhaustion.
            ///
            /// @param machine Machine doing the search.
            /// @param bytes Requested storage.
            /// @return Start of the reservation, or zero when no range fits.
            bjit::guest::Address Find(bjit::guest::Machine& machine, std::uint32_t bytes)
            {
                const auto first = Next.load(std::memory_order_relaxed);
                if (bytes <= End - first)
                {
                    if (const auto result = machine.ReserveMemory(first, End, bytes))
                    {
                        return *result;
                    }
                }
                if (first != Begin)
                {
                    return machine.ReserveMemory(Begin, End, bytes).value_or(0);
                }
                return 0;
            }
        };

        /// bKRNL maps 64 MiB starting at 0x80000000. MemoryWatch tracks the first 128 MiB there
        /// (MemoryWatch::PhysicalSize). DirectSound also reserves pages in the upper half on demand.
        constinit Window Physical = { 0x84000000, 0x88000000 };
        /// Unused space above the physical window and below bKRNL's system stacks and pool.
        constinit Window General = { 0x88000000, 0xD0000000 };
    }

    GAllocation::~GAllocation()
    {
        Reset();
    }

    GAllocation::GAllocation(GAllocation&& other) noexcept :
        owner(std::exchange(other.owner, nullptr)),
        address(std::exchange(other.address, 0)),
        size(std::exchange(other.size, 0))
    {
    }

    GAllocation& GAllocation::operator=(GAllocation&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            owner = std::exchange(other.owner, nullptr);
            address = std::exchange(other.address, 0);
            size = std::exchange(other.size, 0);
        }
        return *this;
    }

    bool GAllocation::Reserve(bjit::guest::Machine& machine, std::uint32_t bytes)
    {
        return ReserveIn(machine, bytes, false);
    }

    bool GAllocation::ReserveSparse(bjit::guest::Machine& machine, std::uint32_t bytes)
    {
        return ReserveIn(machine, bytes, false, true);
    }

    bool GAllocation::Commit(std::uint32_t offset, std::uint32_t bytes)
    {
        return owner && bytes && offset < size && bytes <= size - offset && owner->CommitMemory(address + offset, bytes).has_value();
    }

    bool GAllocation::ReservePhysical(bjit::guest::Machine& machine, std::uint32_t bytes)
    {
        return ReserveIn(machine, bytes, true);
    }

    bool GAllocation::ReserveIn(bjit::guest::Machine& machine, std::uint32_t bytes, bool physical, bool sparse)
    {
        auto& window = physical ? Physical : General;
        if (owner || !bytes || bytes > window.End - window.Begin)
        {
            return false;
        }
        const auto base = window.Find(machine, bytes);
        if (!base)
        {
            return false;
        }
        owner = &machine;
        address = base;
        size = bytes;
        if (!sparse && !Commit(0, bytes))
        {
            Reset();
            return false;
        }
        window.Next.store(base + bytes, std::memory_order_relaxed);
        return true;
    }

    void GAllocation::Reset() noexcept
    {
        if (owner)
        {
            static_cast<void>(owner->ReleaseMemory(address));
            auto& window = address < Physical.End ? Physical : General;
            auto next = window.Next.load(std::memory_order_relaxed);
            while (address < next && !window.Next.compare_exchange_weak(next, address, std::memory_order_relaxed))
            {
            }
            owner = nullptr;
            address = 0;
            size = 0;
        }
    }
}
