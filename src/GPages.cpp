#include <foundry/GPages.hpp>

#include <algorithm>
#include <utility>

namespace foundry
{
    bool GPages::Append(GAllocation&& allocation)
    {
        if (!allocation)
            return false;
        const auto start = allocation.GetAddress();
        const auto next = std::ranges::lower_bound(ranges, start, {}, &Entry::Start);
        if ((next != ranges.end() && next->Start - start < allocation.GetSize()) ||
            (next != ranges.begin() && start - next[-1].Start < pages[next[-1].Index].GetSize()))
            return false;

        // Reserve the ownership slot before inserting. A failed index allocation
        // leaves both the previous pages and the caller's reservation intact.
        if (pages.size() == pages.capacity())
            pages.reserve(std::max<std::size_t>(4, pages.size() * 2));
        ranges.insert(next, Entry{ start, pages.size() });
        pages.push_back(std::move(allocation));
        return true;
    }

    std::optional<std::size_t> GPages::Find(bjit::guest::Address address) const noexcept
    {
        const auto next = std::ranges::upper_bound(ranges, address, {}, &Entry::Start);
        if (next == ranges.begin())
            return {};
        const auto& range = next[-1];
        if (address - range.Start >= pages[range.Index].GetSize())
            return {};
        return range.Index;
    }

    void GPages::Clear() noexcept
    {
        ranges.clear();
        pages.clear();
    }
}
