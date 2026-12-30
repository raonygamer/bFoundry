#include <foundry/fixes/PickupPool.hpp>

#include <bjit/guest/Machine.hpp>
#include <foundry/fixes/detail/PickupPages.hpp>
#include <runner/tests/Suite.hpp>

#include <limits>

/// Boundaries exercised without a running title. The native object constructors run only in the game.
namespace
{
    using foundry::GAllocation;
    using foundry::GPointer;
    using foundry::fixes::PickupPages;
    using foundry::fixes::PickupPool;
    using runner::tests::Suite;
    using Manager = black::PickupManager;

    /// Inline fallback available when the title signatures do not resolve.
    void Inline()
    {
        Manager manager = {};
        black::Pickup other = {};
        RUNNER_CHECK(PickupPool::GetCapacity(manager) == manager.Items.size());
        for (std::size_t i = 0; i < manager.Items.size(); ++i)
        {
            RUNNER_CHECK(PickupPool::Prepare(manager) == i);
            RUNNER_CHECK(PickupPool::Find(manager, i) == nullptr);
            RUNNER_CHECK(!PickupPool::Index(manager, manager.Items[i]));
            manager.Occupied[i] = 1;
            RUNNER_CHECK(PickupPool::Find(manager, i) == &manager.Items[i]);
            RUNNER_CHECK(PickupPool::Index(manager, manager.Items[i]) == i);
        }
        RUNNER_CHECK(!PickupPool::Find(manager, manager.Items.size()));
        RUNNER_CHECK(!PickupPool::Find(manager, std::numeric_limits<std::size_t>::max()));
        RUNNER_CHECK(!PickupPool::Index(manager, other));
        RUNNER_CHECK(!PickupPool::Prepare(manager));
        manager.Occupied[37] = 0;
        manager.Items[37].Removing = 1;
        RUNNER_CHECK(!PickupPool::Prepare(manager));
        manager.Items[37].Removing = 0;
        RUNNER_CHECK(PickupPool::Prepare(manager) == 37);
    }

    /// @param page Page under construction.
    /// @return Whether every slot is vacant and has aligned private scratch memory.
    bool Initialize(PickupPages::Page& page)
    {
        for (std::size_t i = 0; i < PickupPages::Width; ++i)
        {
            const auto& item = page.Slots.Items[i];
            if (!item.Object.Methods || item.Removing || page.Slots.Occupied[i])
                return false;
            const auto& buffers = page.Instances[i];
            if (GPointer<const std::byte>::Of(buffers.Body.data()).GetAddress() % 16 ||
                GPointer<const std::byte>::Of(buffers.Shape.data()).GetAddress() % 16)
                return false;
        }
        return true;
    }

    /// Grow past several vector reallocations. A partial or failed page must never become visible.
    void Stable()
    {
        bjit::guest::Machine machine;
        GAllocation original;
        RUNNER_CHECK(original.Reserve(machine, sizeof(Manager)));
        if (!original)
            return;
        const GPointer<Manager> root(original.GetAddress());
        PickupPages pool;
        pool.Reset(*root);
        RUNNER_CHECK(!pool.Prepare(machine, Initialize));
        root->Items.front().Object.Methods = root.As<black::ScriptObjectMethods>();
        root->Occupied.fill(1);
        RUNNER_CHECK(!pool.Prepare(machine, [](auto&)
        {
            return false;
        }));
        RUNNER_CHECK(pool.Count() == 0);
        constexpr std::size_t Pages = 9;
        constexpr auto Width = PickupPages::Width;
        std::array<GPointer<Manager>, Pages + 1> bases = { root };
        for (std::size_t i = Width; i < (Pages + 1) * Width; ++i)
        {
            const auto index = pool.Prepare(machine, Initialize);
            RUNNER_CHECK(index == i);
            if (!index)
                return;
            const auto page = i / Width;
            auto& slots = pool.Get(page - 1);
            bases[page] = GPointer<Manager>::Of(&slots);
            slots.Occupied[i % Width] = 1;
            slots.Items[i % Width].SpawnFrame = static_cast<std::uint32_t>(i);
        }
        RUNNER_CHECK(pool.Count() == Pages);
        for (std::size_t p = 0; p < Pages; ++p)
        {
            const auto next = pool.Next(bases[p].GetAddress());
            RUNNER_CHECK(next == bases[p + 1]);
            if (!next)
                return;
            for (const auto& item : next->Items)
            {
                RUNNER_CHECK(pool.Locate(item) == item.SpawnFrame);
                RUNNER_CHECK(item.Object.Methods == root->Items.front().Object.Methods);
            }
        }
        RUNNER_CHECK(!pool.Next(bases.back().GetAddress()) && !pool.Next(0));
        auto& early = pool.Get(0);
        early.Occupied[17] = 0;
        early.Items[17].Removing = 1;
        pool.Revisit(Width + 17);
        pool.Get(6).Occupied[2] = 0;
        pool.Revisit(7 * Width + 2);
        RUNNER_CHECK(pool.Prepare(machine, Initialize) == 7 * Width + 2);
        early.Items[17].Removing = 0;
        RUNNER_CHECK(pool.Prepare(machine, Initialize) == Width + 17);
        pool.Reset(*root);
        RUNNER_CHECK(!pool.Count() && !pool.Next(root.GetAddress()));
        std::array<std::byte, 1> probe;
        for (std::size_t i = 1; i <= Pages; ++i)
            RUNNER_CHECK(!machine.ReadMemory(bases[i].GetAddress(), probe));
        RUNNER_CHECK(machine.ReadMemory(root.GetAddress(), probe));
    }

    const Suite Original(BRUNNER_TEST_NAME, "inline-manager", Inline); ///< Fallback and deferred removals.
    const Suite Overflow(BRUNNER_TEST_NAME, "stable-pages", Stable);   ///< Multi-page allocation, identity and release.
}
