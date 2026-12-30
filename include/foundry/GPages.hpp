#pragma once

#include <foundry/GAllocation.hpp>

#include <optional>
#include <vector>

namespace foundry
{
    /// Stable guest ranges ordered by insertion, with a reverse index for title callbacks.
    ///
    /// @note Confine a set to one machine and its owning thread. Clear it only after
    ///       the title has dropped every reference to the contents.
    class FOUNDRY_API GPages
    {
    public:
        /// Starts with no committed pages.
        GPages() noexcept = default;
        GPages(const GPages&) = delete;
        GPages& operator=(const GPages&) = delete;

        /// @param allocation Fully initialized range. Ownership transfers only on success.
        /// @return Whether the range is present, disjoint and indexed.
        bool Append(GAllocation&& allocation);

        /// @param address Address inside a committed page.
        /// @return Insertion index, or no value for gaps and addresses outside this pool.
        std::optional<std::size_t> Find(bjit::guest::Address address) const noexcept;

        /// @param index Insertion index below GetSize().
        /// @return Base address of the corresponding reservation.
        bjit::guest::Address operator[](std::size_t index) const noexcept
        {
            return pages[index].GetAddress();
        }

        /// @return Number of inserted ranges.
        std::size_t GetSize() const noexcept
        {
            return pages.size();
        }

        /// Releases the entire set, including all guest mappings.
        void Clear() noexcept;

    private:
        /// Address order can differ from insertion order after reuse or a wrap in the allocator.
        struct Entry
        {
            bjit::guest::Address Start; ///< First byte of the reservation.
            std::size_t Index;          ///< Position in pages.
        };

        std::vector<GAllocation> pages; ///< Guest objects stay fixed when these owners move.
        std::vector<Entry> ranges;      ///< Sorted on Start for logarithmic reverse lookup.
    };
}
