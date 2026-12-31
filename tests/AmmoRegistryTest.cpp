#include <foundry/arsenal/AmmoRegistry.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <cstdint>

/// Numbering and storage of the added kinds. The title's code using them runs only in the game.
namespace
{
    using foundry::GAllocation;
    using foundry::GPointer;
    using foundry::arsenal::AmmoCatalog;
    using foundry::arsenal::AmmoRegistry;
    using foundry::arsenal::AmmoReserves;
    using runner::tests::Suite;

    /// A name keeps its number, whoever registers it again.
    void Numbering()
    {
        AmmoCatalog catalog(10, 3);
        RUNNER_CHECK(!catalog.Get(0) && !catalog.Get(10) && !catalog.Find("mod:slug"));
        RUNNER_CHECK(catalog.Add({ .Name = "mod:slug", .Limit = 20, .Box = 5 }) == 10u);
        RUNNER_CHECK(catalog.Add({ .Name = "mod:shell", .Limit = 4 }) == 11u);
        RUNNER_CHECK(catalog.Add({ .Name = "mod:slug", .Limit = 30 }) == 10u);
        RUNNER_CHECK(catalog.GetSize() == 2 && catalog.Get(10)->Limit == 30 && !catalog.Get(10)->Box);
        RUNNER_CHECK(catalog.Find("mod:shell") == 11u && catalog.Get(11)->Name == "mod:shell");
        RUNNER_CHECK(!catalog.Add({ .Name = "slug", .Limit = 1 }));
        RUNNER_CHECK(!catalog.Add({ .Name = "mod:empty" }));
        RUNNER_CHECK(catalog.Add({ .Name = "mod:last", .Limit = 65535 }) == 12u);
        RUNNER_CHECK(!catalog.Add({ .Name = "mod:more", .Limit = 1 }));
        RUNNER_CHECK(catalog.Add({ .Name = "mod:last", .Limit = 1 }) == 12u);
        RUNNER_CHECK(!catalog.Get(13) && !catalog.Get(UINT32_MAX));
    }

    /// Blocks stay in place while pages are added, since the title's registers point into them.
    void Storage()
    {
        bjit::guest::Machine machine;
        AmmoReserves reserves;
        RUNNER_CHECK(reserves.Prepare(machine) && reserves.Prepare(machine));
        RUNNER_CHECK(!reserves.Find(0x1000));
        auto& first = reserves.Access(machine, 0x1000);
        RUNNER_CHECK(first.front() == 0 && first.back() == 0);
        first.front() = 7;
        first.back() = 9;
        for (std::uint32_t owner = 1; owner < 300; ++owner)
        {
            auto& block = reserves.Access(machine, 0x1000 + owner * 0x900);
            RUNNER_CHECK(&block != &first && block.front() == 0);
            block.fill(static_cast<std::uint16_t>(owner));
        }
        RUNNER_CHECK(&reserves.Access(machine, 0x1000) == &first && reserves.Find(0x1000) == &first);
        RUNNER_CHECK(first.front() == 7 && first.back() == 9);
        RUNNER_CHECK(reserves.Find(0x1000 + 299 * 0x900)->back() == 299);
        // The title indexes a block as if BLACK's ten came before it.
        const auto base = GPointer<AmmoReserves::Block>::Of(&first).GetAddress() - AmmoRegistry::RetailKinds * 2;
        RUNNER_CHECK(bjit::guest::Load<std::uint16_t>(base + (AmmoRegistry::MostKinds - 1) * 2) == 9);
        reserves.Clear(0x1000);
        reserves.Clear(0x55);
        RUNNER_CHECK(first.front() == 0 && first.back() == 0 && !reserves.Find(0x55));
        RUNNER_CHECK(reserves.Find(0x1900)->front() == 1);
    }

    /// Without the title's code nothing is hooked and no kind can be added, while BLACK's names still resolve.
    void Unavailable()
    {
        bjit::guest::Machine machine;
        AmmoRegistry registry(machine);
        RUNNER_CHECK(!registry.IsAvailable());
        RUNNER_CHECK(!registry.Register({ .Name = "mod:slug", .Limit = 20 }));
        RUNNER_CHECK(registry.Find("black:pistol") == 0u && registry.Find("black:magnum") == 9u);
        RUNNER_CHECK(registry.GetName(6) == "black:sniper" && registry.GetName(10).empty());
        black::Inventory inventory = {};
        inventory.Ammo[3] = 40;
        RUNNER_CHECK(registry.GetReserve(inventory, 3) == 40 && registry.GetReserve(inventory, 10) == 0);
        RUNNER_CHECK(!registry.SetReserve(inventory, 10, 5) && !registry.Add(inventory, 10, 5));
    }

    const Suite Numbers(BRUNNER_TEST_NAME, "numbering", Numbering);    ///< Names and capacity.
    const Suite Blocks(BRUNNER_TEST_NAME, "storage", Storage);         ///< Guest memory shared with the title.
    const Suite Absent(BRUNNER_TEST_NAME, "unavailable", Unavailable); ///< Unknown title code.
}
