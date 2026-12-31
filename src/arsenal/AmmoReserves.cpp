#include <foundry/arsenal/detail/AmmoReserves.hpp>

#include <foundry/GPointer.hpp>

#include <bjit/guest/Machine.hpp>

#include <utility>

namespace foundry::arsenal
{
    bool AmmoReserves::Prepare(bjit::guest::Machine& machine)
    {
        if (pages.GetSize())
            return true;
        GAllocation page;
        if (!page.Reserve(machine, PerPage * sizeof(Block)) || !pages.Append(std::move(page)))
            return false;
        used = 1;
        return true;
    }

    const AmmoReserves::Block* AmmoReserves::Find(bjit::guest::Address owner) const noexcept
    {
        const auto found = blocks.find(owner);
        return found == blocks.end() ? nullptr : found->second.Get();
    }

    AmmoReserves::Block& AmmoReserves::Access(bjit::guest::Machine& machine, bjit::guest::Address owner)
    {
        if (const auto found = blocks.find(owner); found != blocks.end())
            return *found->second;
        if (used == pages.GetSize() * PerPage)
        {
            GAllocation page;
            if (!page.Reserve(machine, PerPage * sizeof(Block)) || !pages.Append(std::move(page)))
            {
                Block& shared = *GPointer<Block>(pages[0]);
                shared.fill(0);
                return shared;
            }
        }
        const GPointer<Block> block(static_cast<bjit::guest::Address>(pages[used / PerPage] + used % PerPage * sizeof(Block)));
        blocks.emplace(owner, block);
        ++used;
        return *block;
    }

    void AmmoReserves::Clear(bjit::guest::Address owner) noexcept
    {
        if (const auto found = blocks.find(owner); found != blocks.end())
            found->second->fill(0);
    }
}
