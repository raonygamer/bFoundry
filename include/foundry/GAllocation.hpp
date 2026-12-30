#pragma once

#include <foundry/Export.hpp>

#include <bjit/guest/Memory.hpp>

namespace bjit::guest
{
    class Machine;
}

namespace foundry
{
    /// Owns a block of committed guest pages for storage the runtime lends to the game.
    ///
    /// @note The machine must outlive the block and the block must outlive all users of its addresses,
    ///       including work queued on other threads. Use GAllocator for objects the game will free.
    class FOUNDRY_API GAllocation
    {
    public:
        /// Starts empty.
        GAllocation() noexcept = default;
        /// Gives the pages back to bJIT.
        ~GAllocation();
        /// @param other Owner to take the pages from, left empty.
        GAllocation(GAllocation&& other) noexcept;
        /// Releases any previous block and takes ownership without moving the pages.
        ///
        /// @param other Owner to take the pages from, left empty unless assigning to itself.
        /// @return This owner.
        GAllocation& operator=(GAllocation&& other) noexcept;
        /// Pages have a single owner.
        GAllocation(const GAllocation&) = delete;
        /// Pages have a single owner.
        GAllocation& operator=(const GAllocation&) = delete;

        /// Commits zeroed storage for objects accessed by the CPU.
        ///
        /// @param machine Machine that owns the address space.
        /// @param bytes Number of bytes to make available.
        /// @return False for zero bytes, an existing block or insufficient space. Keeps any existing block.
        bool Reserve(bjit::guest::Machine& machine, std::uint32_t bytes);

        /// Commits zeroed storage in the extension of the physical window for GPU resources.
        ///
        /// @param machine Machine that owns the address space.
        /// @param bytes Number of bytes to make available.
        /// @return False for zero bytes, an existing block or insufficient space. Keeps any existing block.
        /// @note These pages can be addressed by their physical offsets. They have no write-combined alias.
        bool ReservePhysical(bjit::guest::Machine& machine, std::uint32_t bytes);

        /// Releases the block, if any. All addresses borrowed from it become invalid.
        void Reset() noexcept;

        /// @return Whether pages are available.
        explicit operator bool() const noexcept
        {
            return address != 0;
        }

        /// @return Page-aligned guest address or zero when empty.
        bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        /// @return Requested bytes, excluding any page padding, or zero when empty.
        std::uint32_t GetSize() const noexcept
        {
            return size;
        }

    private:
        /// Reserves and commits all pages together.
        ///
        /// @param machine Machine that owns the address space.
        /// @param bytes Requested storage.
        /// @param physical Selects the GPU-visible range.
        /// @return Whether a new block was committed.
        bool ReserveIn(bjit::guest::Machine& machine, std::uint32_t bytes, bool physical);

        bjit::guest::Machine* owner = nullptr; ///< Machine holding the reservation.
        bjit::guest::Address address = 0;      ///< First committed page.
        std::uint32_t size = 0;                ///< Bytes the caller requested.
    };
}
