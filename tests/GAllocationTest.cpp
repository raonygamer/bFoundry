#include <foundry/GAllocation.hpp>
#include <foundry/GPages.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <utility>

namespace
{
    using foundry::GAllocation;
    using runner::tests::Suite;

    /// A failed request leaves any earlier pages intact, and releasing them permits reuse.
    void Lifetime()
    {
        bjit::guest::Machine machine;
        GAllocation first;
        RUNNER_CHECK(!first && !first.GetAddress() && !first.GetSize());
        RUNNER_CHECK(!first.Reserve(machine, 0));
        RUNNER_CHECK(!first.Reserve(machine, UINT32_MAX));
        RUNNER_CHECK(!first.ReservePhysical(machine, UINT32_MAX));
        constexpr std::uint32_t Bytes = bjit::guest::PageSize + 1;
        RUNNER_CHECK(first.Reserve(machine, Bytes));
        if (!first)
        {
            return;
        }
        const auto base = first.GetAddress();
        RUNNER_CHECK(base % bjit::guest::PageSize == 0);
        RUNNER_CHECK(first.GetSize() == Bytes);
        const auto last = base + Bytes - 1;
        RUNNER_CHECK(!bjit::guest::Load<std::uint8_t>(last));
        bjit::guest::Store<std::uint8_t>(last, 42);
        RUNNER_CHECK(!first.ReservePhysical(machine, Bytes));
        RUNNER_CHECK(first.GetAddress() == base && bjit::guest::Load<std::uint8_t>(last) == 42);
        GAllocation second(std::move(first));
        RUNNER_CHECK(!first && !first.GetSize() && second.GetAddress() == base);
        RUNNER_CHECK(first.Reserve(machine, Bytes));
        const auto previous = first.GetAddress();
        RUNNER_CHECK(previous != base);
        first = std::move(second);
        std::array<std::byte, 1> byte = {};
        RUNNER_CHECK(!machine.ReadMemory(previous, byte));
        RUNNER_CHECK(!second && first.GetAddress() == base && first.GetSize() == Bytes);
        RUNNER_CHECK(machine.ReadMemory(last, byte) && byte[0] == std::byte{ 42 });
        first.Reset();
        first.Reset();
        RUNNER_CHECK(!first && !machine.ReadMemory(base, byte));
    }

    /// Simultaneous GPU and CPU reservations use distinct pages and respect other owners.
    void Ranges()
    {
        bjit::guest::Machine machine;
        std::array<std::byte, 1> byte = {};
        GAllocation general;
        RUNNER_CHECK(general.Reserve(machine, 1));
        RUNNER_CHECK(general.GetAddress() >= 0x88000000 && general.GetAddress() < 0xD0000000);
        bjit::guest::Address released = 0;
        {
            GAllocation gpu;
            RUNNER_CHECK(gpu.ReservePhysical(machine, 1));
            released = gpu.GetAddress();
            RUNNER_CHECK(released >= 0x84000000 && released < 0x88000000);
            RUNNER_CHECK(machine.ReadMemory(released, byte));
            GAllocation other;
            RUNNER_CHECK(other.ReservePhysical(machine, 1) && other.GetAddress() != released);
            RUNNER_CHECK(!other.Reserve(machine, 1));
        }
        RUNNER_CHECK(!machine.ReadMemory(released, byte));
        RUNNER_CHECK(machine.ReadMemory(general.GetAddress(), byte));
    }

    /// Insert noncontiguous guest ranges out of address order and look up both edges.
    void Reverse()
    {
        bjit::guest::Machine machine;
        foundry::GPages pages;
        std::array<GAllocation, 24> blocks;
        RUNNER_CHECK(!pages.Append(GAllocation{}));
        RUNNER_CHECK(!pages.Find(0));
        for (auto& block : blocks)
        {
            RUNNER_CHECK(block.Reserve(machine, 713));
            if (!block)
                return;
        }
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            auto& block = blocks[i * 7 % blocks.size()];
            const auto start = block.GetAddress();
            RUNNER_CHECK(pages.Append(std::move(block)));
            RUNNER_CHECK(pages.GetSize() == i + 1 && pages[i] == start && !block);
        }
        const auto released = pages[0];
        for (std::size_t i = 0; i < pages.GetSize(); ++i)
        {
            RUNNER_CHECK(!pages.Find(pages[i] - 1));
            RUNNER_CHECK(pages.Find(pages[i]) == i);
            RUNNER_CHECK(pages.Find(pages[i] + 712) == i);
            RUNNER_CHECK(!pages.Find(pages[i] + 713));
        }
        pages.Clear();
        RUNNER_CHECK(!pages.GetSize() && !pages.Find(released));
        std::array<std::byte, 1> probe = {};
        RUNNER_CHECK(!machine.ReadMemory(released, probe));
    }

    const Suite Insertion(BRUNNER_TEST_NAME, "reverse-index", Reverse); ///< Lookup after growth and retirement.
    const Suite Ownership(BRUNNER_TEST_NAME, "lifetime", Lifetime);     ///< Commitment, moves and reuse.
    const Suite Locations(BRUNNER_TEST_NAME, "ranges", Ranges);         ///< Disjoint ranges and destruction.
}
